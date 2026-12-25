#pragma once

#include "minicz/voice.h"
#include "minicz/tone_bank.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace minicz {

class Synth {
public:
    static constexpr std::size_t VoiceCount = 16;

    void setSampleRate(float sampleRate) noexcept;
    void setVoiceParameters(const VoiceParameters& parameters) noexcept;
    void setTone(const CZ1Tone& tone) noexcept;
    bool storeProgramTone(std::uint8_t program, const CZ1Tone& tone) noexcept;
    bool selectProgram(std::uint8_t program) noexcept;
    std::uint8_t currentProgram() const noexcept { return currentProgram_; }
    bool currentToneName(char* output, std::size_t capacity) const noexcept;
    bool hasProgram(std::uint8_t program) const noexcept;
    bool exportToneBank(std::uint8_t* output, std::size_t capacity) const noexcept;
    bool importToneBank(const std::uint8_t* input, std::size_t length) noexcept;
    void clearTone() noexcept;
    void setPitchBend(float semitones) noexcept;
    void setModulationWheel(std::uint8_t value) noexcept;
    void setMidiVolume(std::uint8_t value) noexcept;
    void setMidiExpression(std::uint8_t value) noexcept;
    void setMasterVolume(std::uint8_t value) noexcept;
    void setChorusParameters(bool enabled, std::uint8_t rate,
                             std::uint8_t depth, std::uint8_t mix) noexcept;
    void setSustainPedal(bool pressed) noexcept;
    void noteOn(std::uint8_t note, std::uint8_t velocity) noexcept;
    void noteOff(std::uint8_t note) noexcept;
    void allNotesOff() noexcept;
    void panic() noexcept;
    float process() noexcept;
    void processStereo(float& left, float& right) noexcept;

    std::size_t activeVoiceCount() const noexcept;

private:
    std::array<Voice, VoiceCount> voices_{};
    std::array<std::uint32_t, VoiceCount> age_{};
    VoiceParameters parameters_{};
    CZ1Tone tone_{};
    bool hasTone_ = false;
    CZ1ToneBank programBank_{};
    std::uint8_t currentProgram_ = 0;
    std::uint32_t ageCounter_ = 0;
    float pitchBendSemitones_ = 0.0f;
    float modulationWheel_ = 0.0f;
    float midiVolume_ = 1.0f;
    float midiExpression_ = 1.0f;
    float masterVolume_ = 1.0f;
    bool sustainPedal_ = false;
    struct ChorusState {
        static constexpr std::size_t BufferSize = 4096;
        std::array<float, BufferSize> left{};
        std::array<float, BufferSize> right{};
        float sampleRate = 48000.0f;
        float phase = 0.0f;
        float rateHz = 0.6f;
        float depthSamples = 240.0f;
        float mix = 0.35f;
        std::size_t writeIndex = 0;
        bool enabled = false;
    } chorus_{};
};

} // namespace minicz
