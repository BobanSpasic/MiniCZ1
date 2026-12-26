/* SPDX-License-Identifier: BSD-3-Clause
 * Copyright (c) Devin Acker
 * CZ/uPD933 phase-transfer and window behavior independently implemented
 * from the documented MAME uPD933 device model (see LICENSES/BSD-3-Clause-uPD933.txt).
 */
#include "minicz/cz1_pd.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace minicz {
namespace {
constexpr float kPi = 3.14159265358979323846f;
// The uPD933 phase result is a 0..2047 index. A fixed table avoids calling
// cos() in the sample loop; function-local static initialization happens on
// oscillator construction, not during normal process() calls.
const std::array<float, 2048>& cosineTable() noexcept {
    static const std::array<float, 2048> table = [] {
        std::array<float, 2048> values{};
        for (std::size_t i = 0; i < values.size(); ++i)
            values[i] = 1.0f - std::cos((2.0f * kPi * static_cast<float>(i)) / 2047.0f);
        return values;
    }();
    return table;
}
}

CZ1PhaseDistortionOscillator::CZ1PhaseDistortionOscillator() noexcept {
    (void) cosineTable(); // Build the lookup table before entering the audio render path.
}

void CZ1PhaseDistortionOscillator::setSampleRate(float sampleRate) noexcept {
    if (std::isfinite(sampleRate) && sampleRate > 0.0f) {
        m_sampleRate = sampleRate;
        setFrequency(m_frequencyHz);
    }
}

void CZ1PhaseDistortionOscillator::setFrequency(float hz) noexcept {
    if (!std::isfinite(hz) || hz <= 0.0f) {
        m_frequencyHz = 0.0f;
        m_increment = 0;
        return;
    }
    m_frequencyHz = hz;
    // The phase accumulator is unsigned Q0.32: one full wrap is one cycle.
    // Keep the division in double precision, then quantize once to the chip-like
    // integer increment used on every sample.
    const double scaled = static_cast<double>(hz) * 4294967296.0 / m_sampleRate;
    m_increment = static_cast<std::uint32_t>(std::min(
        scaled, static_cast<double>(std::numeric_limits<std::uint32_t>::max())));
}

void CZ1PhaseDistortionOscillator::setDcw(float value) noexcept {
    m_dcw = std::clamp(std::isfinite(value) ? value : 0.0f, 0.0f, 1023.0f);
}

void CZ1PhaseDistortionOscillator::setControl(const CZ1WaveConfig& config) noexcept {
    m_control = config;
}

void CZ1PhaseDistortionOscillator::reset(std::uint32_t phase) noexcept {
    m_phase = phase;
}

std::uint16_t CZ1PhaseDistortionOscillator::phaseTransfer(
    CZ1Wave wave, std::uint16_t pos, std::uint16_t pivot,
    std::uint16_t dcw) noexcept {
    // pos and pivot are 11-bit phase-domain values. The pivot is clamped away
    // from zero so malformed/extreme DCW values cannot divide by zero.
    const std::uint32_t p = pos;
    const std::uint32_t pv = std::max<std::uint32_t>(1u, pivot);
    switch (wave) {
    case CZ1Wave::Saw:
        return static_cast<std::uint16_t>(p < pv
            ? p * 0x400u / pv
            : 0x400u + (p - pv) * 0x400u / (0x800u - pv));
    case CZ1Wave::Square: {
        const std::uint32_t half = p & 0x3FFu;
        const std::uint32_t phase = half < pv ? half * 0x400u / pv : 0x3FFu;
        return static_cast<std::uint16_t>(phase | (p & 0x400u));
    }
    case CZ1Wave::Pulse:
        return static_cast<std::uint16_t>(p < pv * 2u
            ? p * 0x800u / (pv * 2u) : 0x7FFu);
    case CZ1Wave::Null:
        return 0;
    case CZ1Wave::SinePulse:
        return static_cast<std::uint16_t>(p < pv
            ? p * 0x800u / pv
            : (p - pv) * 0x800u / (0x800u - pv));
    case CZ1Wave::SawPulse:
        if (p < 0x400u) return static_cast<std::uint16_t>(p);
        if (p < pv + 0x400u)
            return static_cast<std::uint16_t>(0x400u + (p & 0x3FFu) * 0x400u / pv);
        return 0x7FFu;
    case CZ1Wave::MultiSine:
        return static_cast<std::uint16_t>((p + ((p * dcw) >> 6u)) & 0x7FFu);
    case CZ1Wave::Pulse2: {
        const std::uint32_t half = p & 0x3FFu;
        return static_cast<std::uint16_t>(half < pv
            ? half * 0x400u / pv : 0x7FFu);
    }
    }
    return 0;
}

std::uint16_t CZ1PhaseDistortionOscillator::windowTransfer(
    CZ1Window window, std::uint16_t pos) noexcept {
    // Windowing is a separate transfer from the carrier phase distortion.
    // Keeping it independent is important: several native combinations use
    // the same carrier waveform with different cycle-amplitude windows.
    const std::uint32_t p = pos;
    switch (window) {
    case CZ1Window::None:
        return 0;
    case CZ1Window::Saw:
        return pos;
    case CZ1Window::Triangle: {
        std::uint32_t value = (p & 0x3FFu) * 2u;
        if (p < 0x400u) value ^= 0x7FEu;
        return static_cast<std::uint16_t>(value);
    }
    case CZ1Window::Trapezoid:
        return static_cast<std::uint16_t>(p >= 0x400u ? (p & 0x3FFu) * 2u : 0u);
    case CZ1Window::Pulse:
        return static_cast<std::uint16_t>(p < 0x400u ? p * 2u : 0x7FFu);
    case CZ1Window::DoubleSaw:
    case CZ1Window::DoubleSawAlias6:
    case CZ1Window::DoubleSawAlias7:
        return static_cast<std::uint16_t>((0x3FFu ^ (p & 0x3FFu)) * 2u);
    }
    return 0;
}

float CZ1PhaseDistortionOscillator::process() noexcept {
    // The upper 11 bits address the 2048-step chip phase domain. The top bit
    // also selects the second waveform when that native line option is enabled.
    const std::uint16_t pos = static_cast<std::uint16_t>(m_phase >> 21u);
    const bool second = m_control.line2Enabled && ((m_phase & 0x80000000u) != 0);
    const CZ1Wave wave = second ? m_control.line2 : m_control.line1;
    // MAME's uPD933 update_pitch_step() limits DCW as pitch rises:
    // dcw_limit = 0x400 - min(0x400, pitch_step >> (PITCH_SHIFT - 2)).
    // With the chip's 40 kHz phase accumulator this is approximately
    // 1024 - frequency * 0.2048. It prevents narrow phase windows from
    // collapsing at high pitches and reduces aliasing.
    const auto pitchStepQuarter = static_cast<std::uint16_t>(
        std::min(1024.0f, m_frequencyHz * 0.2048f));
    const auto pitchDcwLimit = static_cast<std::uint16_t>(1024u - pitchStepQuarter);
    const std::uint16_t dcw = std::min(
        static_cast<std::uint16_t>(m_dcw), pitchDcwLimit);
    const std::uint16_t pivot = static_cast<std::uint16_t>(0x400u - dcw);
    const std::uint16_t phase = phaseTransfer(wave, pos, pivot, dcw);
    const std::uint16_t window = windowTransfer(m_control.window, pos);
    const float attenuation = static_cast<float>(0x800u - window) * (1.0f / 2048.0f);
    const float carrier = cosineTable()[phase];
    const float output = carrier * attenuation - 1.0f;
    m_phase += m_increment;
    return output;
}

} // namespace minicz
