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

std::uint16_t CZ1EnvelopeValueCodec::maximumHumanRate(CZ1EnvelopeDomain domain) noexcept {
    return domain == CZ1EnvelopeDomain::DCA ? 106u : 99u;
}

std::uint16_t CZ1EnvelopeValueCodec::maximumHumanLevel(CZ1EnvelopeDomain domain) noexcept {
    return domain == CZ1EnvelopeDomain::DCO ? 123u : 99u;
}

bool CZ1EnvelopeValueCodec::humanToMachineRate(CZ1EnvelopeDomain domain,
                                                std::uint16_t human,
                                                std::uint8_t& machine) noexcept {
    if (human > maximumHumanRate(domain)) return false;
    std::uint32_t value = 0u;
    switch (domain) {
    case CZ1EnvelopeDomain::DCO:
        value = static_cast<std::uint32_t>(human) * 127u / 99u;
        break;
    case CZ1EnvelopeDomain::DCW:
    case CZ1EnvelopeDomain::DCA:
        value = static_cast<std::uint32_t>(human) * 119u / 99u;
        if (domain == CZ1EnvelopeDomain::DCW) value += 8u;
        break;
    default: return false;
    }
    if (domain == CZ1EnvelopeDomain::DCA && human == 0u) value = 0u;
    if (value > 127u) return false;
    machine = static_cast<std::uint8_t>(value);
    return true;
}

bool CZ1EnvelopeValueCodec::machineToHumanRate(CZ1EnvelopeDomain domain,
                                                std::uint8_t machine,
                                                std::uint16_t& human) noexcept {
    if (machine > 127u) return false;
    std::uint32_t value = 0u;
    switch (domain) {
    case CZ1EnvelopeDomain::DCO:
        value = machine == 0u ? 0u : machine == 127u ? 99u :
            static_cast<std::uint32_t>(machine) * 99u / 127u + 1u;
        break;
    case CZ1EnvelopeDomain::DCW:
        if (machine < 8u) return false;
        value = machine == 127u ? 99u : machine == 8u ? 0u :
            static_cast<std::uint32_t>(machine - 8u) * 99u / 119u + 1u;
        break;
    case CZ1EnvelopeDomain::DCA:
        value = machine == 0u ? 0u : machine == 119u ? 99u :
            static_cast<std::uint32_t>(machine) * 99u / 119u + 1u;
        break;
    default: return false;
    }
    if (value > maximumHumanRate(domain)) return false;
    human = static_cast<std::uint16_t>(value);
    return true;
}

bool CZ1EnvelopeValueCodec::humanToMachineLevel(CZ1EnvelopeDomain domain,
                                                 std::uint16_t human,
                                                 std::uint8_t& machine) noexcept {
    if (human > maximumHumanLevel(domain)) return false;
    std::uint32_t value = 0u;
    switch (domain) {
    case CZ1EnvelopeDomain::DCO:
        value = human > 63u ? human + 4u : human;
        break;
    case CZ1EnvelopeDomain::DCW:
        value = static_cast<std::uint32_t>(human) * 127u / 99u;
        break;
    case CZ1EnvelopeDomain::DCA:
        value = human == 0u ? 0u : human + 28u;
        break;
    default: return false;
    }
    if (value > 127u) return false;
    machine = static_cast<std::uint8_t>(value);
    return true;
}

bool CZ1EnvelopeValueCodec::machineToHumanLevel(CZ1EnvelopeDomain domain,
                                                 std::uint8_t machine,
                                                 std::uint16_t& human) noexcept {
    if (machine > 127u) return false;
    std::uint32_t value = 0u;
    switch (domain) {
    case CZ1EnvelopeDomain::DCO:
        // Machine codes 0x40..0x43 are gaps in the documented human table.
        if (machine > 63u && machine < 68u) return false;
        value = machine > 63u ? machine - 4u : machine;
        break;
    case CZ1EnvelopeDomain::DCW:
        value = machine == 0u ? 0u : machine == 127u ? 99u :
            static_cast<std::uint32_t>(machine) * 99u / 127u + 1u;
        break;
    case CZ1EnvelopeDomain::DCA:
        if (machine != 0u && machine < 29u) return false;
        value = machine == 0u ? 0u : machine - 28u;
        break;
    default: return false;
    }
    if (value > maximumHumanLevel(domain)) return false;
    human = static_cast<std::uint16_t>(value);
    return true;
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
