#pragma once

#include "minicz/cz1_tone.h"

#include <cstdint>

namespace minicz {

// Discrete uPD933 phase-distortion transfer functions with the independent
// cycle-window stage. The oscillator is intentionally independent of voice
// envelopes and Circle so it can be regression-tested on a host.
class CZ1PhaseDistortionOscillator {
public:
    CZ1PhaseDistortionOscillator() noexcept;
    void setSampleRate(float sampleRate) noexcept;
    void setFrequency(float hz) noexcept;
    void setDcw(float value) noexcept;
    void setControl(const CZ1WaveConfig& config) noexcept;
    void reset(std::uint32_t phase = 0) noexcept;

    float process() noexcept;
    std::uint32_t phase() const noexcept { return m_phase; }

private:
    static std::uint16_t phaseTransfer(CZ1Wave wave, std::uint16_t pos,
                                       std::uint16_t pivot, std::uint16_t dcw) noexcept;
    static std::uint16_t windowTransfer(CZ1Window window,
                                        std::uint16_t pos) noexcept;

    std::uint32_t m_phase = 0;
    std::uint32_t m_increment = 0;
    float m_sampleRate = 48000.0f;
    float m_frequencyHz = 0.0f;
    float m_dcw = 0.0f;
    CZ1WaveConfig m_control{};
};

} // namespace minicz
