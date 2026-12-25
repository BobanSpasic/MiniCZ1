/* SPDX-License-Identifier: GPL-3.0-only */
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

// uPD933 logarithmic DCA transfer table, retained from the BSD-3-Clause
// MAME-derived native CZ implementation (Devin Acker; see LICENSES/).
constexpr float kCZAmplitude[128] = {
    0,4,5,5,5,6,6,7,7,8,8,9,9,10,11,12,
    12,13,14,15,16,18,19,20,22,23,25,27,29,31,33,36,
    38,41,44,47,51,54,58,63,67,72,77,83,89,96,103,110,
    118,127,136,146,157,168,180,194,208,223,239,257,275,296,317,340,
    365,392,421,451,484,520,558,598,642,689,739,793,851,914,980,1052,
    1129,1212,1300,1395,1497,1606,1724,1850,1985,2130,2286,2453,2632,2824,3031,3252,
    3490,3745,4019,4313,4628,4966,5329,5718,6136,6585,7066,7582,8136,8731,9369,10054,
    10789,11577,12423,13331,14305,15351,16473,17676,18968,20355,21842,23438,25151,26990,28962,31079
};

float nativeAmplitude(float level, std::uint8_t attenuation,
                      std::uint8_t velocitySense, float velocity) noexcept {
    const float bounded = std::clamp(level, 0.0f, 127.0f);
    const auto index = static_cast<unsigned>(bounded);
    float amplitude = kCZAmplitude[index];
    if (index < 127u)
        amplitude += (kCZAmplitude[index + 1u] - amplitude) * (bounded - static_cast<float>(index));
    const float vel = std::clamp(velocity, 0.0f, 127.0f);
    const float sensitivity = 1.0f -
        ((127.0f - vel) * static_cast<float>(velocitySense)) / (127.0f * 15.0f);
    return (amplitude / 32768.0f) *
           (static_cast<float>(15u - std::min<std::uint8_t>(attenuation, 15u)) / 15.0f) *
           std::clamp(sensitivity, 0.0f, 1.0f);
}

CZ1WaveConfig lineWaveConfig(const CZ1Tone& tone, std::uint8_t line) noexcept {
    const std::size_t offset = line == 0u ? 14u : 71u;
    const std::uint16_t word = static_cast<std::uint16_t>(
        (static_cast<std::uint16_t>(tone.raw[offset]) << 8u) | tone.raw[offset + 1u]);
    CZ1WaveConfig config = CZ1WaveConfig::decode(word);
    // Each physical line has its own paired-wave selector and window.
    config.line1 = line == 0u
        ? static_cast<CZ1Wave>((word >> 13u) & 7u)
        : static_cast<CZ1Wave>((word >> 13u) & 7u);
    return config;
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
    const bool duplicateLineA = (nativeTone_.raw[0] & 0x03u) == 2u;
    for (std::uint8_t line = 0; line < 2u; ++line) {
        const std::uint8_t sourceLine = duplicateLineA ? 0u : line;
        for (std::uint8_t domain = 0; domain < 3u; ++domain) {
            CZ1EnvelopeDefinition definition{};
            if (CZ1EnvelopeDefinition::decode(nativeTone_, sourceLine, domains[domain],
                                               sampleRate_, definition)) {
                nativeEnvelopes_[line * 3u + domain].setDefinition(definition);
            }
        }
    }
}

float Voice::nativeVibrato() noexcept {
    const std::uint8_t* raw = nativeTone_.raw.data();
    const std::uint32_t delay = static_cast<std::uint32_t>(raw[6]) |
                               (static_cast<std::uint32_t>(raw[7]) << 8u);
    const std::uint32_t rate = static_cast<std::uint32_t>(raw[9]) |
                              (static_cast<std::uint32_t>(raw[10]) << 8u);
    const std::uint32_t depth = static_cast<std::uint32_t>(raw[12]) |
                               (static_cast<std::uint32_t>(raw[13]) << 8u);
    ++vibratoTicks_;
    const double delaySamples = static_cast<double>(delay) *
                                static_cast<double>(sampleRate_) / 200.0;
    if (static_cast<double>(vibratoTicks_) < delaySamples || depth <= 1u || rate == 0u)
        return 0.0f;

    const double phaseStep = static_cast<double>(rate) * 200.0 * 65536.0 /
                             static_cast<double>(sampleRate_);
    vibratoPhase_ += static_cast<std::uint32_t>(phaseStep);
    const std::int32_t x = static_cast<std::int32_t>(vibratoPhase_ >> 16u);
    std::int32_t wave = 0;
    if ((raw[4] & 0x20u) != 0u) {
        wave = 32767 - x;
    } else if ((raw[4] & 0x08u) != 0u) {
        wave = x < 32768 ? x * 2 - 32768 : 98303 - x * 2;
    } else if ((raw[4] & 0x04u) != 0u) {
        wave = x - 32768;
    } else {
        wave = x < 32768 ? -32768 : 32767;
    }
    // CC1 adds up to one extra copy of the patch-programmed vibrato depth.
    // The patch's own vibrato remains active with the wheel at zero.
    const float depthScale = 1.0f + modulationWheel_ +
        aftertouch_ * static_cast<float>(aftertouchModulationDepth_) / 99.0f;
    return static_cast<float>(wave) * static_cast<float>(depth) * depthScale *
           (1.0f / 8388608.0f);
}

void Voice::configureNativeOscillators() noexcept {
    nativeOscillatorA_.setSampleRate(sampleRate_);
    nativeOscillatorB_.setSampleRate(sampleRate_);
    nativeOscillatorA_.setControl(lineWaveConfig(nativeTone_, 0u));
    nativeOscillatorB_.setControl(lineWaveConfig(nativeTone_, 1u));
}

void Voice::setSampleRate(float sampleRate) noexcept {
    if (!std::isfinite(sampleRate) || sampleRate <= 1.0f) return;
    sampleRate_ = sampleRate;
    oscillatorA_.setSampleRate(sampleRate);
    oscillatorB_.setSampleRate(sampleRate);
    nativeOscillatorA_.setSampleRate(sampleRate);
    nativeOscillatorB_.setSampleRate(sampleRate);
    configureDefaultEnvelopes();
    if (hasNativeTone_) {
        configureNativeEnvelopes();
        configureNativeOscillators();
    }
}

void Voice::setParameters(const VoiceParameters& parameters) noexcept {
    parameters_ = parameters;
}

bool Voice::setTone(const CZ1Tone& tone) noexcept {
    nativeTone_ = tone;
    hasNativeTone_ = true;
    configureNativeEnvelopes();
    configureNativeOscillators();
    return true;
}

void Voice::clearTone() noexcept {
    hasNativeTone_ = false;
    for (auto& envelope : nativeEnvelopes_) envelope.setDefinition(CZ1EnvelopeDefinition{});
}

float Voice::midiNoteToHz(std::uint8_t note) noexcept {
    return 440.0f * std::pow(2.0f, (static_cast<float>(note) - 69.0f) / 12.0f);
}

void Voice::setPitchBend(float semitones) noexcept {
    if (!std::isfinite(semitones)) return;
    pitchBendSemitones_ = std::clamp(semitones, -24.0f, 24.0f);
}

void Voice::setPerformancePitchOffset(float semitones) noexcept {
    if (!std::isfinite(semitones)) return;
    performancePitchOffsetSemitones_ = std::clamp(semitones, -48.0f, 48.0f);
}

void Voice::setPitchTransition(float initialOffsetSemitones,
                                std::uint32_t durationSamples) noexcept {
    if (!std::isfinite(initialOffsetSemitones)) return;
    pitchTransitionSemitones_ = std::clamp(initialOffsetSemitones, -48.0f, 48.0f);
    pitchTransitionSamples_ = durationSamples;
    pitchTransitionStep_ = durationSamples == 0u
        ? 0.0f : -pitchTransitionSemitones_ / static_cast<float>(durationSamples);
    if (durationSamples == 0u) pitchTransitionSemitones_ = 0.0f;
}

void Voice::setModulationWheel(float amount) noexcept {
    if (!std::isfinite(amount)) return;
    modulationWheel_ = std::clamp(amount, 0.0f, 1.0f);
}

void Voice::setOutputGain(float gain) noexcept {
    if (!std::isfinite(gain)) return;
    outputGain_ = std::clamp(gain, 0.0f, 1.0f);
}

void Voice::setAftertouch(float amount) noexcept {
    if (!std::isfinite(amount)) return;
    aftertouch_ = std::clamp(amount, 0.0f, 1.0f);
}

void Voice::setAftertouchParameters(std::uint8_t modulationDepth,
                                    std::uint8_t amplitudeRange) noexcept {
    aftertouchModulationDepth_ = std::min<std::uint8_t>(modulationDepth, 99u);
    aftertouchAmplitudeRange_ = std::min<std::uint8_t>(amplitudeRange, 15u);
}

void Voice::noteOn(std::uint8_t note, float velocity) noexcept {
    // Melodee's native CZ voice preserves the per-line DC-removal state when
    // a voice is retriggered/reused. Resetting it to zero creates an avoidable
    // discontinuity at the next oscillator attack.
    const bool wasActive = active_;
    const float previousDcA = nativeDcA_;
    const float previousDcB = nativeDcB_;
    sustainDeferred_ = false;
    pitchTransitionSemitones_ = 0.0f;
    pitchTransitionStep_ = 0.0f;
    pitchTransitionSamples_ = 0u;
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
    nativeOscillatorA_.reset();
    nativeOscillatorB_.reset();
    nativeDcA_ = wasActive ? previousDcA : 0.0f;
    nativeDcB_ = wasActive ? previousDcB : 0.0f;
    noiseState_ = 0x6D2B79F5u ^ (static_cast<std::uint32_t>(note_) << 16u);
    noisePitchSemitones_ = 0.0f;
    otherLinePitchSemitones_ = 0.0f;
    vibratoPhase_ = 0;
    vibratoTicks_ = 0;
    if (hasNativeTone_) {
        for (auto& envelope : nativeEnvelopes_) envelope.noteOn();
    } else {
        dcoA_.noteOn(); dcwA_.noteOn(); dcaA_.noteOn();
        dcoB_.noteOn(); dcwB_.noteOn(); dcaB_.noteOn();
    }
    active_ = true;
}

void Voice::noteOff() noexcept {
    sustainDeferred_ = false;
    if (hasNativeTone_) {
        for (auto& envelope : nativeEnvelopes_) envelope.noteOff();
    } else {
        dcoA_.noteOff(); dcwA_.noteOff(); dcaA_.noteOff();
        dcoB_.noteOff(); dcwB_.noteOff(); dcaB_.noteOff();
    }
}

void Voice::releaseSustain() noexcept {
    if (sustainDeferred_) noteOff();
}

void Voice::kill() noexcept {
    sustainDeferred_ = false;
    dcoA_.reset(); dcwA_.reset(); dcaA_.reset();
    dcoB_.reset(); dcwB_.reset(); dcaB_.reset();
    for (auto& envelope : nativeEnvelopes_) envelope.setDefinition(CZ1EnvelopeDefinition{});
    nativeDcA_ = nativeDcB_ = 0.0f;
    active_ = false;
}

float Voice::process() noexcept {
    if (pitchTransitionSamples_ != 0u) {
        pitchTransitionSemitones_ += pitchTransitionStep_;
        if (--pitchTransitionSamples_ == 0u) pitchTransitionSemitones_ = 0.0f;
    }
    // All allocated voices are processed once per host sample. Keep their
    // chip-clock phase running even while idle so newly allocated notes
    // share the same 40 kHz / eight-sample modulation latch cadence.
    chipLatchThisSample_ = false;
    chipClockAccumulator_ += 40000.0f / sampleRate_;
    while (chipClockAccumulator_ >= 1.0f) {
        if ((chipSampleCounter_ & 7u) == 0u) chipLatchThisSample_ = true;
        ++chipSampleCounter_;
        chipClockAccumulator_ -= 1.0f;
    }
    if (!active_) return 0.0f;
    if (hasNativeTone_) {
        const std::uint8_t lineMode = nativeTone_.raw[0] & 0x03u;
        const bool useA = lineMode != 1u;
        const bool useB = lineMode != 0u;
        const bool duplicateLineA = lineMode == 2u;
        const float velocity = velocity_ * 127.0f;
        const float octave = ((nativeTone_.raw[0] >> 2u) & 3u) == 1u ? 12.0f :
                             ((nativeTone_.raw[0] >> 2u) & 3u) == 2u ? -12.0f : 0.0f;
        const std::uint16_t controlWord = static_cast<std::uint16_t>(
            (static_cast<std::uint16_t>(nativeTone_.raw[14]) << 8u) | nativeTone_.raw[15]);
        // MAME's uPD933 register model makes the modulation bits in the
        // line-A waveform word control the paired line-B voice. The bits are
        // independent: ring enable (5), pitch enable (4), pitch source (3),
        // and subtract/mute-previous (2).
        const bool ringEnabled = (controlWord & 0x0020u) != 0u;
        const bool pitchModEnabled = (controlWord & 0x0010u) != 0u;
        const bool noisePitchSource = (controlWord & 0x0008u) != 0u;
        const bool mutePrevious = (controlWord & 0x0004u) != 0u;
        const float vibrato = nativeVibrato();

        float lineOut[2] = {0.0f, 0.0f};
        for (std::uint8_t line = 0; line < 2u; ++line) {
            if ((line == 0u && !useA) || (line == 1u && !useB)) continue;
            const std::uint8_t sourceLine = duplicateLineA ? 0u : line;
            const std::size_t offset = sourceLine == 0u ? 0u : 57u;
            const std::size_t envIndex = static_cast<std::size_t>(line) * 3u;
            const float pitchEnv = nativeEnvelopes_[envIndex].process();
            const float dcwEnv = nativeEnvelopes_[envIndex + 1u].process();
            const unsigned keyDistance = note_ > 36u ? note_ - 36u : 0u;
            const float dcaRateScale = 1.0f +
                (static_cast<float>(nativeTone_.raw[16u + offset] & 0x0Fu) *
                 static_cast<float>(keyDistance) / 96.0f);
            const float dcaEnv = nativeEnvelopes_[envIndex + 2u].processScaled(dcaRateScale);

            const std::uint8_t pitchSense = static_cast<std::uint8_t>(
                15u - (nativeTone_.raw[54u + offset] >> 4u));
            const std::uint8_t waveSense = static_cast<std::uint8_t>(
                15u - (nativeTone_.raw[37u + offset] >> 4u));
            const float pitch = pitchEnv *
                (1.0f - ((127.0f - velocity) * pitchSense) / (127.0f * 15.0f));
            float dcw = dcwEnv *
                (1.0f - ((127.0f - velocity) * waveSense) / (127.0f * 15.0f));
            const std::uint8_t dcwKeyFollow = nativeTone_.raw[18u + offset];
            if (dcwKeyFollow != 0u && keyDistance != 0u)
                dcw *= std::max(0.0f, 1.0f -
                    (static_cast<float>(dcwKeyFollow) * static_cast<float>(keyDistance)) /
                    (255.0f * 48.0f));
            const float detune = (line == 1u && !duplicateLineA)
                ? (static_cast<float>(nativeTone_.raw[3]) +
                   static_cast<float>(nativeTone_.raw[2] >> 2u) * (1.0f / 64.0f)) *
                  (nativeTone_.raw[1] ? -1.0f : 1.0f)
                : 0.0f;

            float modulationPitch = 0.0f;
            if (line == 1u && pitchModEnabled) {
                if (noisePitchSource) {
                    modulationPitch = noisePitchSemitones_;
                } else {
                    // The alternate-line source is latched on the same
                    // eight-chip-sample boundary as the noise source.
                    modulationPitch = otherLinePitchSemitones_;
                }
            }

            const float frequency = midiNoteToHz(note_) *
                std::pow(2.0f, (octave + pitch + detune + vibrato +
                                pitchBendSemitones_ + performancePitchOffsetSemitones_ + pitchTransitionSemitones_ + modulationPitch) / 12.0f);
            auto& oscillator = line == 0u ? nativeOscillatorA_ : nativeOscillatorB_;
            oscillator.setFrequency(frequency);
            oscillator.setDcw(dcw);
            float sample = oscillator.process();

            float& dc = line == 0u ? nativeDcA_ : nativeDcB_;
            dc += (sample - dc) * (1.0f / 1024.0f);
            sample = (sample - dc) * 0.5f;

            const std::uint8_t attenuation = static_cast<std::uint8_t>(
                nativeTone_.raw[16u + offset] >> 4u);
            const std::uint8_t ampSense = static_cast<std::uint8_t>(
                15u - (nativeTone_.raw[20u + offset] >> 4u));
            lineOut[line] = sample * nativeAmplitude(dcaEnv, attenuation, ampSense, velocity);

            // The uPD933 ring multiplier is applied to the second physical
            // voice using the immediately preceding voice's output sample.
            if (line == 1u && ringEnabled && useA)
                lineOut[1] *= lineOut[0];
        }

        float mixed = 0.0f;
        if (useA && useB) {
            // MAME sums A and B. The "mute previous" bit subtracts A from
            // B's contribution, so the pair sum becomes B (or A*B in ring
            // mode). A common 0.5 pair normalization keeps MiniCZ1's
            // polyphonic headroom policy unchanged.
            mixed = mutePrevious ? lineOut[1] : (lineOut[0] + lineOut[1]) * 0.5f;
        } else {
            // With only one physical line active there is no paired sample
            // to subtract; the output bit must not silence that lone line.
            mixed = useA ? lineOut[0] : useB ? lineOut[1] : 0.0f;
        }

        // MAME's uPD933 stream runs at 40 kHz (4.48 MHz / 112 clocks).
        // Pitch/noise modulation latches a new pitch value every eight chip
        // samples, independent of the host's 44.1/48 kHz output rate.
        if (pitchModEnabled && useB && chipLatchThisSample_) {
            if (noisePitchSource) {
                noiseState_ ^= noiseState_ << 13u;
                noiseState_ ^= noiseState_ >> 17u;
                noiseState_ ^= noiseState_ << 5u;
                noisePitchSemitones_ = (noiseState_ & 1u) ? 32.0f : 0.0f;
                otherLinePitchSemitones_ = 0.0f;
            } else {
                // MAME latches m_last_sample into the paired voice's signed
                // 7.9 pitch accumulator every eight chip samples. Capture
                // line A for line B's next phase increment, not at the host
                // audio rate.
                otherLinePitchSemitones_ =
                    std::clamp(lineOut[0] * 8.0f, -8.0f, 8.0f);
                noisePitchSemitones_ = 0.0f;
            }
        } else if (!pitchModEnabled) {
            noisePitchSemitones_ = 0.0f;
            otherLinePitchSemitones_ = 0.0f;
        }

        const bool aDone = !useA || !nativeEnvelopes_[2].active();
        const bool bDone = !useB || !nativeEnvelopes_[5].active();
        if (aDone && bDone) active_ = false;
        const float aftertouchGain = 1.0f + aftertouch_ *
            static_cast<float>(aftertouchAmplitudeRange_) / 15.0f;
        return std::clamp(mixed * parameters_.masterLevel * outputGain_ * aftertouchGain,
                          -1.0f, 1.0f);
    }

    const float pitchA = dcoA_.process();
    const float pitchB = dcoB_.process();
    const float warpA = dcwA_.process();
    const float warpB = dcwB_.process();
    const float ampA = dcaA_.process();
    const float ampB = dcaB_.process();
    const float baseHz = midiNoteToHz(note_) * std::pow(2.0f, (pitchBendSemitones_ + performancePitchOffsetSemitones_ + pitchTransitionSemitones_) / 12.0f);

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
    const float aftertouchGain = 1.0f + aftertouch_ *
        static_cast<float>(aftertouchAmplitudeRange_) / 15.0f;
    return std::clamp(out * outputGain_ * aftertouchGain, -1.0f, 1.0f);
}

} // namespace minicz
