#include "minicz/envelope.h"

#include <algorithm>
#include <cmath>

namespace minicz {

void Envelope::setSampleRate(float sampleRate) noexcept {
    if (std::isfinite(sampleRate) && sampleRate > 1.0f) sampleRate_ = sampleRate;
}

void Envelope::setStage(std::size_t index, float seconds, float level) noexcept {
    if (index >= StageCount) return;
    seconds_[index] = std::isfinite(seconds) ? std::clamp(seconds, 0.0f, 30.0f) : 0.0f;
    levels_[index] = std::isfinite(level) ? std::clamp(level, 0.0f, 1.0f) : 0.0f;
}

void Envelope::setSustainStage(std::size_t index) noexcept {
    sustainStage_ = std::min(index, StageCount - 1);
}

void Envelope::beginStage(std::size_t index) noexcept {
    stage_ = std::min(index, StageCount - 1);
    const float target = levels_[stage_];
    const float duration = seconds_[stage_];
    const auto count = static_cast<std::uint32_t>(std::max(1.0f, duration * sampleRate_));
    samplesRemaining_ = count;
    increment_ = (target - value_) / static_cast<float>(count);
}

void Envelope::noteOn() noexcept {
    value_ = 0.0f;
    active_ = true;
    releasing_ = false;
    beginStage(0);
}

void Envelope::noteOff() noexcept {
    if (!active_ || releasing_) return;
    releasing_ = true;
    beginStage(StageCount - 1);
}

void Envelope::reset() noexcept {
    value_ = 0.0f;
    increment_ = 0.0f;
    samplesRemaining_ = 0;
    stage_ = 0;
    active_ = false;
    releasing_ = false;
}

float Envelope::process() noexcept {
    if (!active_) return 0.0f;
    if (samplesRemaining_ > 0) {
        value_ += increment_;
        if (--samplesRemaining_ == 0) value_ = levels_[stage_];
    }

    if (samplesRemaining_ == 0) {
        if (releasing_) {
            active_ = false;
            value_ = 0.0f;
        } else if (stage_ == sustainStage_) {
            // Sustain stage is held until noteOff.
        } else if (stage_ + 1 < StageCount) {
            beginStage(stage_ + 1);
        } else {
            active_ = false;
        }
    }
    return value_;
}

} // namespace minicz
