/* SPDX-License-Identifier: GPL-3.0-only */
#include "minicz/cz1_envelope.h"

#include <algorithm>
#include <cmath>

namespace minicz {
namespace {
constexpr std::uint8_t kEnvelopeBase[2][3] = {{55, 38, 21}, {112, 95, 78}};
constexpr std::uint8_t kEnvelopeEnd[2][3] = {{54, 37, 20}, {111, 94, 77}};

float nativeRatePerSample(std::uint8_t raw, CZ1EnvelopeDomain domain,
                          float sampleRate) noexcept {
    const std::uint32_t machineRate = raw & 0x7Fu;
    const std::uint32_t chipRate = (8u | (machineRate & 7u)) << (machineRate >> 3u);
    float scale = 0.0f;
    switch (domain) {
    case CZ1EnvelopeDomain::DCO: scale = 1.0f / (8.0f * 131072.0f); break;
    case CZ1EnvelopeDomain::DCW: scale = 1.0f / (4.0f * 16384.0f); break;
    case CZ1EnvelopeDomain::DCA: scale = 1.0f / (2.0f * 131072.0f); break;
    }
    return static_cast<float>(chipRate) * (40000.0f / sampleRate) * scale;
}

float nativeTarget(std::uint8_t raw, CZ1EnvelopeDomain domain) noexcept {
    const std::uint32_t value = raw & 0x7Fu;
    switch (domain) {
    case CZ1EnvelopeDomain::DCO:
        return static_cast<float>(value & 0x3Fu) * ((value & 0x40u) ? 2.0f : 0.0625f);
    case CZ1EnvelopeDomain::DCW:
        return static_cast<float>(value) * 8.0f;
    case CZ1EnvelopeDomain::DCA:
        return static_cast<float>(value);
    }
    return 0.0f;
}
}

bool CZ1EnvelopeDefinition::decode(const CZ1Tone& tone, std::uint8_t line,
                                   CZ1EnvelopeDomain domain, float sampleRate,
                                   CZ1EnvelopeDefinition& out) noexcept {
    if (line > 1u || !std::isfinite(sampleRate) || sampleRate <= 0.0f)
        return false;
    const std::uint8_t env = static_cast<std::uint8_t>(domain);
    if (env > 2u) return false;

    CZ1EnvelopeDefinition decoded{};
    const std::uint8_t base = kEnvelopeBase[line][env];
    decoded.rawEnd = tone.raw[kEnvelopeEnd[line][env]];
    decoded.endStage = static_cast<std::uint8_t>(decoded.rawEnd & 7u);
    for (std::uint8_t i = 0; i < 8u; ++i) {
        const std::uint8_t rawRate = tone.raw[base + 2u * i];
        const std::uint8_t rawLevel = tone.raw[base + 2u * i + 1u];
        auto& point = decoded.points[i];
        point.rawRate = rawRate;
        point.rawLevel = rawLevel;
        point.ratePerSample = nativeRatePerSample(rawRate, domain, sampleRate);
        point.target = nativeTarget(rawLevel, domain);
        if ((rawLevel & 0x80u) && decoded.sustainStage < 0 && i < decoded.endStage)
            decoded.sustainStage = static_cast<std::int8_t>(i);
    }
    out = decoded;
    return true;
}

void CZ1Envelope::setDefinition(const CZ1EnvelopeDefinition& definition) noexcept {
    m_definition = definition;
    m_stage = 0;
    m_level = 0.0f;
    m_gate = false;
}

void CZ1Envelope::noteOn() noexcept {
    m_stage = 0;
    m_level = 0.0f;
    m_gate = true;
}

void CZ1Envelope::noteOff() noexcept {
    if (m_gate && m_definition.sustainStage >= 0 &&
        m_stage <= static_cast<std::uint8_t>(m_definition.sustainStage))
        m_stage = static_cast<std::uint8_t>(m_definition.sustainStage + 1);
    m_gate = false;
}

float CZ1Envelope::process() noexcept {
    return processScaled(1.0f);
}

float CZ1Envelope::processScaled(float rateScale) noexcept {
    if (!std::isfinite(rateScale) || rateScale < 0.0f) rateScale = 0.0f;
    float remaining = 1.0f;
    for (unsigned transitions = 0; transitions < 8u && m_stage <= m_definition.endStage; ++transitions) {
        const std::uint8_t stage = m_stage;
        const float target = stage == m_definition.endStage
            ? 0.0f : m_definition.points[stage].target;
        const float rate = m_definition.points[stage].ratePerSample * rateScale;
        const float delta = target - m_level;
        const float distance = std::fabs(delta);
        const float step = rate * remaining;
        if (distance > step) {
            m_level += delta < 0.0f ? -step : step;
            break;
        }
        m_level = target;
        if (m_gate && stage == static_cast<std::uint8_t>(m_definition.sustainStage))
            break;
        ++m_stage;
        if (distance > 0.0f && rate > 0.0f)
            remaining = std::max(0.0f, remaining - distance / rate);
        if (remaining <= 0.0f) break;
    }
    return m_level;
}

} // namespace minicz
