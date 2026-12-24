#include "minicz/pd_oscillator.h"

#include <algorithm>
#include <cmath>

namespace minicz {
namespace {
constexpr float Pi = 3.14159265358979323846f;
constexpr float TwoPi = 2.0f * Pi;
constexpr float MinFrequency = 0.0f;
}

void PdOscillator::setSampleRate(float sampleRate) noexcept {
    if (std::isfinite(sampleRate) && sampleRate > 1.0f) sampleRate_ = sampleRate;
}

void PdOscillator::setFrequency(float frequencyHz) noexcept {
    if (std::isfinite(frequencyHz))
        frequency_ = std::clamp(frequencyHz, MinFrequency, sampleRate_ * 0.45f);
}

void PdOscillator::setDistortion(float amount) noexcept {
    if (std::isfinite(amount)) distortion_ = std::clamp(amount, 0.0f, 1.0f);
}

void PdOscillator::reset(float phase) noexcept {
    phase_ = std::isfinite(phase) ? phase - std::floor(phase) : 0.0f;
}

float PdOscillator::mapPhase(float p) const noexcept {
    // Monotonic phase warping approximations. distortion=0 is linear phase;
    // distortion=1 gives the strongest warp while retaining phase continuity.
    const float d = distortion_;
    switch (waveform_) {
    case PdWaveform::Saw:
        return p;
    case PdWaveform::Square: {
        const float k = 1.0f + 24.0f * d;
        return std::log1p((std::exp(k) - 1.0f) * p) / k;
    }
    case PdWaveform::Pulse: {
        const float k = 1.0f + 10.0f * d;
        return (std::exp(k * p) - 1.0f) / (std::exp(k) - 1.0f);
    }
    case PdWaveform::DoubleSine:
        return p < 0.5f ? 0.5f * (1.0f - std::cos(2.0f * Pi * p))
                        : 0.5f + 0.5f * (1.0f - std::cos(2.0f * Pi * (p - 0.5f))) * 0.5f;
    case PdWaveform::SawPulse: {
        const float split = 0.15f + 0.7f * d;
        return p < split ? 0.5f * p / split : 0.5f + 0.5f * (p - split) / (1.0f - split);
    }
    case PdWaveform::Resonance: {
        const float k = 1.0f + 18.0f * d;
        return std::atan(k * (2.0f * p - 1.0f)) / (2.0f * std::atan(k)) + 0.5f;
    }
    case PdWaveform::DoublePulse: {
        const float k = 1.0f + 12.0f * d;
        const float q = p < 0.5f ? p * 2.0f : (p - 0.5f) * 2.0f;
        const float warped = (std::exp(k * q) - 1.0f) / (std::exp(k) - 1.0f);
        return p < 0.5f ? 0.5f * warped : 0.5f + 0.5f * warped;
    }
    case PdWaveform::Sine:
    default:
        return p;
    }
}

float PdOscillator::process() noexcept {
    const float warped = mapPhase(phase_);
    const float output = std::sin(TwoPi * warped);
    phase_ += frequency_ / sampleRate_;
    if (phase_ >= 1.0f) phase_ -= std::floor(phase_);
    return output;
}

} // namespace minicz
