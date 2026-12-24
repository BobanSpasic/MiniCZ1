#pragma once

#include "minicz/envelope.h"
#include "minicz/pd_oscillator.h"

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
    void noteOn(std::uint8_t note, float velocity) noexcept;
    void noteOff() noexcept;
    void kill() noexcept;
    float process() noexcept;

    bool active() const noexcept { return active_; }
    std::uint8_t note() const noexcept { return note_; }

private:
    static float midiNoteToHz(std::uint8_t note) noexcept;

    float sampleRate_ = 48000.0f;
    VoiceParameters parameters_{};
    PdOscillator oscillatorA_{};
    PdOscillator oscillatorB_{};
    Envelope dcoA_{};
    Envelope dcwA_{};
    Envelope dcaA_{};
    Envelope dcoB_{};
    Envelope dcwB_{};
    Envelope dcaB_{};
    std::uint8_t note_ = 0;
    float velocity_ = 0.0f;
    bool active_ = false;
};

} // namespace minicz
