#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace minicz {

// Eight-stage level envelope. Segment times are seconds and levels are
// normalized 0..1. Sustain holds the selected stage until note-off.
class Envelope {
public:
    static constexpr std::size_t StageCount = 8;

    void setSampleRate(float sampleRate) noexcept;
    void setStage(std::size_t index, float seconds, float level) noexcept;
    void setSustainStage(std::size_t index) noexcept;
    void noteOn() noexcept;
    void noteOff() noexcept;
    void reset() noexcept;

    float process() noexcept;
    bool active() const noexcept { return active_; }
    float value() const noexcept { return value_; }

private:
    void beginStage(std::size_t index) noexcept;

    std::array<float, StageCount> seconds_{};
    std::array<float, StageCount> levels_{};
    float sampleRate_ = 48000.0f;
    float value_ = 0.0f;
    float increment_ = 0.0f;
    std::size_t stage_ = 0;
    std::size_t sustainStage_ = 7;
    std::uint32_t samplesRemaining_ = 0;
    bool active_ = false;
    bool releasing_ = false;
};

} // namespace minicz
