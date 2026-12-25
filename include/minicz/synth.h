#pragma once

#include "minicz/voice.h"
#include "minicz/tone_bank.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace minicz {

enum class CZ1PerformanceMode : std::uint8_t { Normal, ToneMix, KeySplit };

class Synth {
public:
    static constexpr std::size_t VoiceCount = 16;
    static constexpr std::size_t ToneMixVoiceCount = 4;

    void setSampleRate(float sampleRate) noexcept;
    void setVoiceParameters(const VoiceParameters& parameters) noexcept;
    void setTone(const CZ1Tone& tone) noexcept;
    bool storeProgramTone(std::uint8_t program, const CZ1Tone& tone) noexcept;
    bool selectProgram(std::uint8_t program) noexcept;
    std::uint8_t currentProgram() const noexcept { return currentProgram_; }
    bool currentToneName(char* output, std::size_t capacity) const noexcept;
    bool hasProgram(std::uint8_t program) const noexcept;
    bool copyProgramTone(std::uint8_t program, CZ1Tone& tone) const noexcept;
    bool copyCurrentTone(CZ1Tone& tone) const noexcept;
    bool setSecondaryTone(const CZ1Tone& tone) noexcept;
    bool setPerformance(CZ1PerformanceMode mode, std::uint8_t splitPoint,
                        std::uint8_t level1, std::uint8_t level2,
                        bool tone1Enabled, bool tone2Enabled) noexcept;
    CZ1PerformanceMode performanceMode() const noexcept { return performanceMode_; }
    bool exportToneBank(std::uint8_t* output, std::size_t capacity) const noexcept;
    bool importToneBank(const std::uint8_t* input, std::size_t length) noexcept;
    void clearTone() noexcept;
    void setPitchBend(float semitones) noexcept;
    void setPerformancePitchOffsets(float tone1Semitones, float tone2Semitones) noexcept;
    void setPitchEffects(bool portamentoEnabled, std::uint8_t portamentoTime,
                         bool portamentoSweep, bool glideEnabled,
                         std::int8_t glideNote, std::uint8_t glideTime) noexcept;
    void setPitchEffectsByZone(bool portamentoLower, bool glideLower,
                               bool portamentoUpper, bool glideUpper,
                               std::uint8_t portamentoTime, bool portamentoSweep,
                               std::int8_t glideNote, std::uint8_t glideTime) noexcept;
    void setModulationWheel(std::uint8_t value) noexcept;
    void setModulationEnabled(bool enabled) noexcept;
    void setAftertouchParameters(std::uint8_t modulationDepth, std::uint8_t amplitudeRange) noexcept;
    void setChannelAftertouch(std::uint8_t value) noexcept;
    void setPolyAftertouch(std::uint8_t note, std::uint8_t value) noexcept;
    void resetAftertouch() noexcept;
    void setMidiVolume(std::uint8_t value) noexcept;
    void setMidiExpression(std::uint8_t value) noexcept;
    void setMasterVolume(std::uint8_t value) noexcept;
    void setChorusParameters(bool enabled, std::uint8_t rate,
                             std::uint8_t depth, std::uint8_t mix) noexcept;
    void setPerformanceChorus(bool tone1Enabled, bool tone2Enabled) noexcept;
    void setSustainPedal(bool pressed) noexcept;
    void setSplitSustainEnabled(bool lower, bool upper) noexcept;
    void noteOn(std::uint8_t note, std::uint8_t velocity) noexcept;
    void noteOff(std::uint8_t note) noexcept;
    void allNotesOff() noexcept;
    void panic() noexcept;
    float process() noexcept;
    void processStereo(float& left, float& right) noexcept;

    std::size_t activeVoiceCount() const noexcept;
    std::size_t deferredVoiceCount() const noexcept;

private:
    std::array<Voice, VoiceCount> voices_{};
    std::array<std::uint32_t, VoiceCount> age_{};
    VoiceParameters parameters_{};
    CZ1Tone tone_{};
    CZ1Tone secondaryTone_{};
    bool hasTone_ = false;
    bool hasSecondaryTone_ = false;
    CZ1PerformanceMode performanceMode_ = CZ1PerformanceMode::Normal;
    std::uint8_t splitPoint_ = 24;
    float tone1Gain_ = 1.0f;
    float tone2Gain_ = 1.0f;
    bool tone1Enabled_ = true;
    bool tone2Enabled_ = true;
    CZ1ToneBank programBank_{};
    std::uint8_t currentProgram_ = 0;
    std::uint32_t ageCounter_ = 0;
    float sampleRate_ = 48000.0f;
    float pitchBendSemitones_ = 0.0f;
    std::array<bool, 2> portamentoEnabled_{};
    std::uint8_t portamentoTime_ = 0u;
    bool portamentoSweep_ = false;
    std::array<bool, 2> glideEnabled_{};
    std::int8_t glideNote_ = 0;
    std::uint8_t glideTime_ = 0u;
    std::array<std::uint8_t, 2> lastNote_{};
    std::array<bool, 2> hasLastNote_{};
    float tone1PitchOffsetSemitones_ = 0.0f;
    float tone2PitchOffsetSemitones_ = 0.0f;
    float modulationWheel_ = 0.0f;
    bool modulationEnabled_ = true;
    float channelAftertouch_ = 0.0f;
    std::array<float, 128> polyAftertouch_{};
    std::uint8_t aftertouchModulationDepth_ = 50u;
    std::uint8_t aftertouchAmplitudeRange_ = 0u;
    float midiVolume_ = 1.0f;
    float midiExpression_ = 1.0f;
    float masterVolume_ = 1.0f;
    bool sustainPedal_ = false;
    bool lowerSustainEnabled_ = true;
    bool upperSustainEnabled_ = true;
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
    } chorus_{}, chorusTone2_{};
    bool performanceChorusConfigured_ = false;
    bool tone1ChorusEnabled_ = false;
    bool tone2ChorusEnabled_ = false;
};

} // namespace minicz
