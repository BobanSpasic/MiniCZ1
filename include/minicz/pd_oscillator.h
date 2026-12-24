#pragma once

#include <cstdint>

namespace minicz {

// CZ-inspired oscillator families. The curves are analytical approximations,
// not bit-exact reproductions of Casio's proprietary DCO transfer functions.
enum class PdWaveform : std::uint8_t {
    Saw = 0,
    Square,
    Pulse,
    DoubleSine,
    SawPulse,
    Resonance,
    DoublePulse,
    Sine
};

class PdOscillator {
public:
    void setSampleRate(float sampleRate) noexcept;
    void setFrequency(float frequencyHz) noexcept;
    void setWaveform(PdWaveform waveform) noexcept { waveform_ = waveform; }
    void setDistortion(float amount) noexcept;
    void reset(float phase = 0.0f) noexcept;

    float process() noexcept;
    float phase() const noexcept { return phase_; }

private:
    float mapPhase(float phase) const noexcept;

    float sampleRate_ = 48000.0f;
    float frequency_ = 440.0f;
    float phase_ = 0.0f;
    float distortion_ = 0.5f;
    PdWaveform waveform_ = PdWaveform::Saw;
};

} // namespace minicz
