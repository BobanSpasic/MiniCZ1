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

void Voice::configureDefaultEnvelopes() noexcept {
    configureDefaultEnvelope(dcoA_, sampleRate_);
    configureDefaultEnvelope(dcwA_, sampleRate_);
    configureDefaultEnvelope(dcaA_, sampleRate_);
    configureDefaultEnvelope(dcoB_, sampleRate_);
    configureDefaultEnvelope(dcwB_, sampleRate_);
    configureDefaultEnvelope(dcaB_, sampleRate_);
}

void Voice::configureNativeEnvelopes() noexcept {
    constexpr CZ1EnvelopeDomain domains[3] = {
        CZ1EnvelopeDomain::DCO, CZ1EnvelopeDomain::DCW, CZ1EnvelopeDomain::DCA
    };
    for (std::uint8_t line = 0; line < 2u; ++line) {
        for (std::uint8_t domain = 0; domain < 3u; ++domain) {
            CZ1EnvelopeDefinition definition{};
            if (CZ1EnvelopeDefinition::decode(nativeTone_, line, domains[domain],
                                               sampleRate_, definition)) {
                nativeEnvelopes_[line * 3u + domain].setDefinition(definition);
            }
        }
    }
}

void Voice::setSampleRate(float sampleRate) noexcept {
    if (!std::isfinite(sampleRate) || sampleRate <= 1.0f) return;
    sampleRate_ = sampleRate;
    oscillatorA_.setSampleRate(sampleRate);
    oscillatorB_.setSampleRate(sampleRate);
    configureDefaultEnvelopes();
    if (hasNativeTone_) configureNativeEnvelopes();
}

void Voice::setParameters(const VoiceParameters& parameters) noexcept {
    parameters_ = parameters;
}

bool Voice::setTone(const CZ1Tone& tone) noexcept {
    nativeTone_ = tone;
    hasNativeTone_ = true;
    configureNativeEnvelopes();
    return true;
}

void Voice::clearTone() noexcept {
    hasNativeTone_ = false;
    for (auto& envelope : nativeEnvelopes_) envelope.setDefinition(CZ1EnvelopeDefinition{});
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
    if (hasNativeTone_) {
        for (auto& envelope : nativeEnvelopes_) envelope.noteOn();
    } else {
        dcoA_.noteOn(); dcwA_.noteOn(); dcaA_.noteOn();
        dcoB_.noteOn(); dcwB_.noteOn(); dcaB_.noteOn();
    }
    active_ = true;
}

void Voice::noteOff() noexcept {
    if (hasNativeTone_) {
        for (auto& envelope : nativeEnvelopes_) envelope.noteOff();
    } else {
        dcoA_.noteOff(); dcwA_.noteOff(); dcaA_.noteOff();
        dcoB_.noteOff(); dcwB_.noteOff(); dcaB_.noteOff();
    }
}

void Voice::kill() noexcept {
    dcoA_.reset(); dcwA_.reset(); dcaA_.reset();
    dcoB_.reset(); dcwB_.reset(); dcaB_.reset();
    for (auto& envelope : nativeEnvelopes_) envelope.setDefinition(CZ1EnvelopeDefinition{});
    active_ = false;
}

float Voice::process() noexcept {
    if (!active_) return 0.0f;
    if (hasNativeTone_) {
        const float pitchA = nativeEnvelopes_[0].process();
        const float warpA = nativeEnvelopes_[1].process();
        const float ampA = nativeEnvelopes_[2].process();
        const float pitchB = nativeEnvelopes_[3].process();
        const float warpB = nativeEnvelopes_[4].process();
        const float ampB = nativeEnvelopes_[5].process();
        const float baseHz = midiNoteToHz(note_);
        oscillatorA_.setFrequency(baseHz * std::pow(2.0f, pitchA / 12.0f));
        oscillatorB_.setFrequency(baseHz * std::pow(2.0f, pitchB / 12.0f));
        // Until the native CZ phase renderer is connected, DCW is mapped to
        // the prototype oscillator's normalized phase-warp control. DCA stays
        // in its native 0..127 domain until this final output scaling.
        oscillatorA_.setDistortion(std::clamp(warpA / 1023.0f, 0.0f, 1.0f));
        oscillatorB_.setDistortion(std::clamp(warpB / 1023.0f, 0.0f, 1.0f));
        const std::uint8_t lineMode = nativeTone_.raw[0] & 0x03u;
        const bool useA = lineMode != 1u;
        const bool useB = lineMode >= 2u || lineMode == 1u;
        const float a = useA ? oscillatorA_.process() * (ampA / 127.0f) *
                                      parameters_.lineA.level : 0.0f;
        const float b = useB ? oscillatorB_.process() * (ampB / 127.0f) *
                                      parameters_.lineB.level : 0.0f;
        if (!nativeEnvelopes_[2].active() && !nativeEnvelopes_[5].active())
            active_ = false;
        return std::clamp((a + b) * velocity_ * parameters_.masterLevel, -1.0f, 1.0f);
    }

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
