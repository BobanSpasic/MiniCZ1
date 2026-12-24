#include "minicz/voice.h"

#include <algorithm>
#include <cmath>

namespace minicz {
namespace {
void configureDefaultEnvelope(Envelope& env, float sr) noexcept {
    env.setSampleRate(sr);
    env.setStage(0, 0.008f, 1.0f);
    env.setStage(1, 0.12f, 0.75f);
    env.setStage(2, 0.0f, 0.75f);
    env.setStage(3, 0.0f, 0.75f);
    env.setStage(4, 0.0f, 0.75f);
    env.setStage(5, 0.0f, 0.75f);
    env.setStage(6, 0.0f, 0.75f);
    env.setStage(7, 0.35f, 0.0f);
    env.setSustainStage(2);
}
}

void Voice::setSampleRate(float sampleRate) noexcept {
    if (!std::isfinite(sampleRate) || sampleRate <= 1.0f) return;
    sampleRate_ = sampleRate;
    oscillatorA_.setSampleRate(sampleRate);
    oscillatorB_.setSampleRate(sampleRate);
    configureDefaultEnvelope(dcoA_, sampleRate);
    configureDefaultEnvelope(dcwA_, sampleRate);
    configureDefaultEnvelope(dcaA_, sampleRate);
    configureDefaultEnvelope(dcoB_, sampleRate);
    configureDefaultEnvelope(dcwB_, sampleRate);
    configureDefaultEnvelope(dcaB_, sampleRate);
}

void Voice::setParameters(const VoiceParameters& parameters) noexcept {
    parameters_ = parameters;
}

float Voice::midiNoteToHz(std::uint8_t note) noexcept {
    return 440.0f * std::pow(2.0f, (static_cast<float>(note) - 69.0f) / 12.0f);
}

void Voice::noteOn(std::uint8_t note, float velocity) noexcept {
    note_ = note;
    velocity_ = std::clamp(velocity, 0.0f, 1.0f);
    const float baseHz = midiNoteToHz(note_);
    oscillatorA_.setFrequency(baseHz * std::max(0.01f, parameters_.lineA.frequencyRatio));
    oscillatorB_.setFrequency(baseHz * std::max(0.01f, parameters_.lineB.frequencyRatio));
    oscillatorA_.setWaveform(parameters_.lineA.waveform);
    oscillatorB_.setWaveform(parameters_.lineB.waveform);
    oscillatorA_.setDistortion(parameters_.lineA.distortion);
    oscillatorB_.setDistortion(parameters_.lineB.distortion);
    oscillatorA_.reset();
    oscillatorB_.reset();
    dcoA_.noteOn(); dcwA_.noteOn(); dcaA_.noteOn();
    dcoB_.noteOn(); dcwB_.noteOn(); dcaB_.noteOn();
    active_ = true;
}

void Voice::noteOff() noexcept {
    dcoA_.noteOff(); dcwA_.noteOff(); dcaA_.noteOff();
    dcoB_.noteOff(); dcwB_.noteOff(); dcaB_.noteOff();
}

void Voice::kill() noexcept {
    dcoA_.reset(); dcwA_.reset(); dcaA_.reset();
    dcoB_.reset(); dcwB_.reset(); dcaB_.reset();
    active_ = false;
}

float Voice::process() noexcept {
    if (!active_) return 0.0f;
    const float pitchA = dcoA_.process();
    const float pitchB = dcoB_.process();
    const float warpA = dcwA_.process();
    const float warpB = dcwB_.process();
    const float ampA = dcaA_.process();
    const float ampB = dcaB_.process();
    const float baseHz = midiNoteToHz(note_);

    oscillatorA_.setFrequency(baseHz * std::max(0.01f, parameters_.lineA.frequencyRatio) *
        std::pow(2.0f, pitchA * parameters_.lineA.pitchDepthSemitones / 12.0f));
    oscillatorB_.setFrequency(baseHz * std::max(0.01f, parameters_.lineB.frequencyRatio) *
        std::pow(2.0f, pitchB * parameters_.lineB.pitchDepthSemitones / 12.0f));
    oscillatorA_.setDistortion(parameters_.lineA.distortion * warpA);
    oscillatorB_.setDistortion(parameters_.lineB.distortion * warpB);
    const float a = oscillatorA_.process() * ampA * parameters_.lineA.level;
    const float b = oscillatorB_.process() * ampB * parameters_.lineB.level;
    const float out = (a + b) * velocity_ * parameters_.masterLevel;
    if (!dcaA_.active() && !dcaB_.active()) active_ = false;
    return std::clamp(out, -1.0f, 1.0f);
}

} // namespace minicz
