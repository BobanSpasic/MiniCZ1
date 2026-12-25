#pragma once

#include "minicz/envelope.h"
#include "minicz/cz1_envelope.h"
#include "minicz/cz1_tone.h"
#include "minicz/cz1_pd.h"
#include "minicz/pd_oscillator.h"

#include <array>
#include <cstdint>

namespace minicz {

struct PdLineParameters {
    float frequencyRatio = 1.0f;
    float level = 0.5f;
    float pitchDepthSemitones = 0.0f;
    PdWaveform waveform = PdWaveform::Saw;
    float distortion = 0.5f;
};

struct VoiceParameters {
    PdLineParameters lineA{};
    PdLineParameters lineB{2.0f, 0.35f, 0.0f, PdWaveform::DoubleSine, 0.5f};
    float masterLevel = 0.2f;
};

class Voice {
public:
    void setSampleRate(float sampleRate) noexcept;
    void setParameters(const VoiceParameters& parameters) noexcept;
    bool setTone(const CZ1Tone& tone) noexcept;
    void clearTone() noexcept;
    void setPitchBend(float semitones) noexcept;
    void setPerformancePitchOffset(float semitones) noexcept;
    void setPitchTransition(float initialOffsetSemitones, std::uint32_t durationSamples) noexcept;
    void setModulationWheel(float amount) noexcept;
    void setOutputGain(float gain) noexcept;
    void setAftertouch(float amount) noexcept;
    void setAftertouchParameters(std::uint8_t modulationDepth, std::uint8_t amplitudeRange) noexcept;
    void noteOn(std::uint8_t note, float velocity) noexcept;
    void noteOff() noexcept;
    void deferNoteOff() noexcept { sustainDeferred_ = true; }
    void releaseSustain() noexcept;
    void kill() noexcept;
    float process() noexcept;

    bool active() const noexcept { return active_; }
    bool sustainDeferred() const noexcept { return sustainDeferred_; }
    bool hasTone() const noexcept { return hasNativeTone_; }
    std::uint8_t note() const noexcept { return note_; }

private:
    static float midiNoteToHz(std::uint8_t note) noexcept;
    void configureDefaultEnvelopes() noexcept;
    void configureNativeEnvelopes() noexcept;
    void configureNativeOscillators() noexcept;
    float nativeVibrato() noexcept;

    float sampleRate_ = 48000.0f;
    VoiceParameters parameters_{};
    PdOscillator oscillatorA_{};
    PdOscillator oscillatorB_{};
    CZ1PhaseDistortionOscillator nativeOscillatorA_{};
    CZ1PhaseDistortionOscillator nativeOscillatorB_{};
    float nativeDcA_ = 0.0f;
    float nativeDcB_ = 0.0f;
    std::uint32_t noiseState_ = 0x6D2B79F5u;
    float chipClockAccumulator_ = 0.0f;
    std::uint32_t chipSampleCounter_ = 0u;
    bool chipLatchThisSample_ = false;
    float noisePitchSemitones_ = 0.0f;
    float otherLinePitchSemitones_ = 0.0f;
    std::uint32_t vibratoPhase_ = 0;
    std::uint32_t vibratoTicks_ = 0;
    Envelope dcoA_{};
    Envelope dcwA_{};
    Envelope dcaA_{};
    Envelope dcoB_{};
    Envelope dcwB_{};
    Envelope dcaB_{};
    CZ1Tone nativeTone_{};
    std::array<CZ1Envelope, 6> nativeEnvelopes_{};
    bool hasNativeTone_ = false;
    std::uint8_t note_ = 0;
    float velocity_ = 0.0f;
    float pitchBendSemitones_ = 0.0f;
    float performancePitchOffsetSemitones_ = 0.0f;
    float pitchTransitionSemitones_ = 0.0f;
    float pitchTransitionStep_ = 0.0f;
    std::uint32_t pitchTransitionSamples_ = 0u;
    float modulationWheel_ = 0.0f;
    float outputGain_ = 1.0f;
    float aftertouch_ = 0.0f;
    std::uint8_t aftertouchModulationDepth_ = 50u;
    std::uint8_t aftertouchAmplitudeRange_ = 0u;
    bool active_ = false;
    bool sustainDeferred_ = false;
};

} // namespace minicz
