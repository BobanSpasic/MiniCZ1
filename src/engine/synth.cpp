#include "minicz/synth.h"

#include <algorithm>
#include <cmath>

namespace minicz {

void Synth::setSampleRate(float sampleRate) noexcept {
    if (std::isfinite(sampleRate) && sampleRate > 1.0f) sampleRate_ = sampleRate;
    for (auto& voice : voices_) voice.setSampleRate(sampleRate);
    if (std::isfinite(sampleRate) && sampleRate > 1.0f) {
        for (auto* state : {&chorus_, &chorusTone2_}) {
            state->sampleRate = sampleRate;
            state->left.fill(0.0f);
            state->right.fill(0.0f);
            state->writeIndex = 0u;
            state->phase = 0.0f;
        }
    }
}

void Synth::setVoiceParameters(const VoiceParameters& parameters) noexcept {
    parameters_ = parameters;
    for (auto& voice : voices_) voice.setParameters(parameters_);
}

void Synth::setTone(const CZ1Tone& tone) noexcept {
    tone_ = tone;
    hasTone_ = true;
    programBank_.set(currentProgram_, tone);
    const std::size_t end = performanceMode_ == CZ1PerformanceMode::Normal ? VoiceCount : VoiceCount / 2u;
    for (std::size_t i = 0; i < end; ++i) voices_[i].setTone(tone_);
}

bool Synth::storeProgramTone(std::uint8_t program, const CZ1Tone& tone) noexcept {
    if (program >= CZ1ToneBank::ProgramCount || !tone.validNative()) return false;
    programBank_.set(program, tone);
    if (program == currentProgram_) setTone(tone);
    return true;
}

bool Synth::selectProgram(std::uint8_t program) noexcept {
    if (program >= CZ1ToneBank::ProgramCount || !programBank_.get(program, tone_)) return false;
    currentProgram_ = program;
    programBank_.setSelectedProgram(program);
    hasTone_ = true;
    const std::size_t end = performanceMode_ == CZ1PerformanceMode::Normal ? VoiceCount : VoiceCount / 2u;
    for (std::size_t i = 0; i < end; ++i) voices_[i].setTone(tone_);
    return true;
}

bool Synth::hasProgram(std::uint8_t program) const noexcept {
    return programBank_.has(program);
}

bool Synth::copyProgramTone(std::uint8_t program, CZ1Tone& tone) const noexcept {
    return programBank_.get(program, tone);
}

bool Synth::copyCurrentTone(CZ1Tone& tone) const noexcept {
    if (!hasTone_) return false;
    tone = tone_;
    return true;
}

bool Synth::setSecondaryTone(const CZ1Tone& tone) noexcept {
    if (!tone.validNative()) return false;
    secondaryTone_ = tone;
    hasSecondaryTone_ = true;
    if (performanceMode_ != CZ1PerformanceMode::Normal) {
        for (std::size_t i = VoiceCount / 2u; i < VoiceCount; ++i)
            voices_[i].setTone(secondaryTone_);
    }
    return true;
}

bool Synth::setPerformance(CZ1PerformanceMode mode, std::uint8_t splitPoint,
                           std::uint8_t level1, std::uint8_t level2,
                           bool tone1Enabled, bool tone2Enabled) noexcept {
    if (mode != CZ1PerformanceMode::Normal &&
        mode != CZ1PerformanceMode::ToneMix &&
        mode != CZ1PerformanceMode::KeySplit) return false;
    if (mode != CZ1PerformanceMode::Normal && !hasSecondaryTone_) return false;
    if (level1 < 1u || level1 > 15u || level2 < 1u || level2 > 15u)
        return false;
    if (mode == CZ1PerformanceMode::KeySplit &&
        (splitPoint < 1u || splitPoint > 60u)) return false;

    panic();
    performanceMode_ = mode;
    splitPoint_ = splitPoint;
    tone1Gain_ = static_cast<float>(level1) / 15.0f;
    tone2Gain_ = static_cast<float>(level2) / 15.0f;
    tone1Enabled_ = tone1Enabled;
    tone2Enabled_ = tone2Enabled;

    if (mode == CZ1PerformanceMode::Normal) {
        for (auto& voice : voices_) voice.setTone(tone_);
    } else {
        for (std::size_t i = 0; i < VoiceCount / 2u; ++i)
            voices_[i].setTone(tone_);
        for (std::size_t i = VoiceCount / 2u; i < VoiceCount; ++i)
            voices_[i].setTone(secondaryTone_);
    }
    return true;
}

bool Synth::currentToneName(char* output, std::size_t capacity) const noexcept {
    if (output == nullptr || capacity == 0u) return false;
    output[0] = '\0';
    if (!hasTone_) return false;
    constexpr std::size_t NameOffset = 128u;
    constexpr std::size_t NameLength = 16u;
    std::size_t length = NameLength < capacity - 1u ? NameLength : capacity - 1u;
    while (length > 0u && (tone_.raw[NameOffset + length - 1u] == ' ' ||
           tone_.raw[NameOffset + length - 1u] == 0u)) --length;
    for (std::size_t i = 0; i < length; ++i) {
        const unsigned char ch = tone_.raw[NameOffset + i];
        output[i] = (ch >= 32u && ch <= 126u) ? static_cast<char>(ch) : '?';
    }
    output[length] = '\0';
    return true;
}

bool Synth::exportToneBank(std::uint8_t* output, std::size_t capacity) const noexcept {
    return programBank_.encode(output, capacity);
}

bool Synth::importToneBank(const std::uint8_t* input, std::size_t length) noexcept {
    CZ1ToneBank candidate;
    if (!candidate.decode(input, length)) return false;
    programBank_ = candidate;
    currentProgram_ = programBank_.selectedProgram();
    if (programBank_.has(currentProgram_)) return selectProgram(currentProgram_);
    for (std::uint8_t program = 0; program < CZ1ToneBank::ProgramCount; ++program)
        if (programBank_.has(program)) return selectProgram(program);
    clearTone();
    return true;
}

void Synth::clearTone() noexcept {
    hasTone_ = false;
    for (auto& voice : voices_) voice.clearTone();
}

void Synth::setPitchBend(float semitones) noexcept {
    if (!std::isfinite(semitones)) return;
    pitchBendSemitones_ = std::clamp(semitones, -24.0f, 24.0f);
    for (auto& voice : voices_) voice.setPitchBend(pitchBendSemitones_);
}

void Synth::setPerformancePitchOffsets(float tone1Semitones,
                                       float tone2Semitones) noexcept {
    if (!std::isfinite(tone1Semitones) || !std::isfinite(tone2Semitones)) return;
    tone1PitchOffsetSemitones_ = std::clamp(tone1Semitones, -48.0f, 48.0f);
    tone2PitchOffsetSemitones_ = std::clamp(tone2Semitones, -48.0f, 48.0f);
    for (std::size_t i = 0; i < voices_.size(); ++i) {
        const bool tone2Voice = performanceMode_ != CZ1PerformanceMode::Normal &&
            i >= VoiceCount / 2u;
        voices_[i].setPerformancePitchOffset(
            tone2Voice ? tone2PitchOffsetSemitones_ : tone1PitchOffsetSemitones_);
    }
}

void Synth::setPitchEffects(bool portamentoEnabled, std::uint8_t portamentoTime,
                            bool portamentoSweep, bool glideEnabled,
                            std::int8_t glideNote, std::uint8_t glideTime) noexcept {
    setPitchEffectsByZone(portamentoEnabled, glideEnabled,
                          portamentoEnabled, glideEnabled, portamentoTime,
                          portamentoSweep, glideNote, glideTime);
}

void Synth::setPitchEffectsByZone(bool portamentoLower, bool glideLower,
                                  bool portamentoUpper, bool glideUpper,
                                  std::uint8_t portamentoTime, bool portamentoSweep,
                                  std::int8_t glideNote, std::uint8_t glideTime) noexcept {
    portamentoEnabled_[0] = portamentoLower;
    portamentoEnabled_[1] = portamentoUpper;
    portamentoTime_ = std::min<std::uint8_t>(portamentoTime, 99u);
    portamentoSweep_ = portamentoSweep;
    // The CZ-1 does not permit portamento and glide simultaneously in a zone.
    glideEnabled_[0] = glideLower && !portamentoLower;
    glideEnabled_[1] = glideUpper && !portamentoUpper;
    glideNote_ = static_cast<std::int8_t>(std::clamp<int>(glideNote, -12, 12));
    glideTime_ = std::min<std::uint8_t>(glideTime, 99u);
}

void Synth::setModulationWheel(std::uint8_t value) noexcept {
    modulationWheel_ = static_cast<float>(value) / 127.0f;
    for (auto& voice : voices_) voice.setModulationWheel(modulationEnabled_ ? modulationWheel_ : 0.0f);
}

void Synth::setModulationEnabled(bool enabled) noexcept {
    modulationEnabled_ = enabled;
    for (auto& voice : voices_) voice.setModulationWheel(modulationEnabled_ ? modulationWheel_ : 0.0f);
}

void Synth::setAftertouchParameters(std::uint8_t modulationDepth,
                                    std::uint8_t amplitudeRange) noexcept {
    aftertouchModulationDepth_ = std::min<std::uint8_t>(modulationDepth, 99u);
    aftertouchAmplitudeRange_ = std::min<std::uint8_t>(amplitudeRange, 15u);
    for (auto& voice : voices_)
        voice.setAftertouchParameters(aftertouchModulationDepth_,
                                      aftertouchAmplitudeRange_);
}

void Synth::setChannelAftertouch(std::uint8_t value) noexcept {
    channelAftertouch_ = static_cast<float>(value) / 127.0f;
    for (auto& voice : voices_) {
        const auto note = voice.note();
        const float poly = note < polyAftertouch_.size() ? polyAftertouch_[note] : 0.0f;
        voice.setAftertouch(std::max(channelAftertouch_, poly));
    }
}

void Synth::setPolyAftertouch(std::uint8_t note, std::uint8_t value) noexcept {
    if (note >= polyAftertouch_.size()) return;
    polyAftertouch_[note] = static_cast<float>(value) / 127.0f;
    const float amount = std::max(channelAftertouch_, polyAftertouch_[note]);
    for (auto& voice : voices_)
        if (voice.active() && voice.note() == note) voice.setAftertouch(amount);
}

void Synth::resetAftertouch() noexcept {
    channelAftertouch_ = 0.0f;
    polyAftertouch_.fill(0.0f);
    for (auto& voice : voices_) voice.setAftertouch(0.0f);
}

void Synth::setMidiVolume(std::uint8_t value) noexcept {
    midiVolume_ = static_cast<float>(value) / 127.0f;
}

void Synth::setMidiExpression(std::uint8_t value) noexcept {
    midiExpression_ = static_cast<float>(value) / 127.0f;
}

void Synth::setMasterVolume(std::uint8_t value) noexcept {
    masterVolume_ = static_cast<float>(value) / 128.0f;
}

void Synth::setChorusParameters(bool enabled, std::uint8_t rate,
                                std::uint8_t depth, std::uint8_t mix) noexcept {
    const float rateHz = 0.1f + (static_cast<float>(rate) / 127.0f) * 1.9f;
    const float mixAmount = static_cast<float>(mix) / 254.0f;
    for (auto* state : {&chorus_, &chorusTone2_}) {
        state->enabled = enabled;
        state->rateHz = rateHz;
        state->depthSamples = (static_cast<float>(depth) / 127.0f) *
                              (state->sampleRate * 0.006f);
        state->mix = mixAmount;
    }
}

void Synth::setPerformanceChorus(bool tone1Enabled, bool tone2Enabled) noexcept {
    performanceChorusConfigured_ = true;
    tone1ChorusEnabled_ = tone1Enabled;
    tone2ChorusEnabled_ = tone2Enabled;
}

void Synth::setSustainPedal(bool pressed) noexcept {
    if (sustainPedal_ == pressed) return;
    sustainPedal_ = pressed;
    if (!sustainPedal_) {
        for (auto& voice : voices_) voice.releaseSustain();
    }
}

void Synth::setSplitSustainEnabled(bool lower, bool upper) noexcept {
    lowerSustainEnabled_ = lower;
    upperSustainEnabled_ = upper;
}

void Synth::noteOn(std::uint8_t note, std::uint8_t velocity) noexcept {
    if (velocity == 0u) {
        noteOff(note);
        return;
    }

    auto allocate = [this, note, velocity](std::size_t first, std::size_t last,
                                           const CZ1Tone& selectedTone,
                                           bool selectedToneValid,
                                           float gain) noexcept {
        std::size_t selected = last;
        for (std::size_t i = first; i < last; ++i) {
            if (!voices_[i].active()) { selected = i; break; }
        }
        if (selected == last) {
            selected = first;
            for (std::size_t i = first + 1u; i < last; ++i)
                if (age_[i] < age_[selected]) selected = i;
        }
        voices_[selected].setParameters(parameters_);
        voices_[selected].setPitchBend(pitchBendSemitones_);
        const bool tone2Voice = performanceMode_ != CZ1PerformanceMode::Normal &&
            first >= VoiceCount / 2u;
        voices_[selected].setPerformancePitchOffset(
            tone2Voice ? tone2PitchOffsetSemitones_ : tone1PitchOffsetSemitones_);
        voices_[selected].setModulationWheel(modulationEnabled_ ? modulationWheel_ : 0.0f);
        voices_[selected].setAftertouchParameters(aftertouchModulationDepth_,
                                                  aftertouchAmplitudeRange_);
        voices_[selected].setAftertouch(std::max(channelAftertouch_,
                                                 polyAftertouch_[note]));
        voices_[selected].setOutputGain(gain);
        if (selectedToneValid) voices_[selected].setTone(selectedTone);
        else voices_[selected].clearTone();
        voices_[selected].noteOn(note, static_cast<float>(velocity) / 127.0f);
        const std::size_t pool = first >= VoiceCount / 2u ? 1u : 0u;
        float initialOffset = 0.0f;
        float durationMs = 0.0f;
        if (portamentoEnabled_[pool] && hasLastNote_[pool] && portamentoTime_ != 0u) {
            const int interval = static_cast<int>(lastNote_[pool]) - static_cast<int>(note);
            initialOffset = static_cast<float>(interval);
            durationMs = static_cast<float>(portamentoTime_) * 10.0f;
            if (portamentoSweep_) durationMs *= static_cast<float>(std::abs(interval));
        } else if (glideEnabled_[pool] && glideNote_ != 0 && glideTime_ != 0u) {
            initialOffset = static_cast<float>(glideNote_);
            durationMs = static_cast<float>(glideTime_) * 10.0f;
        }
        const auto transitionSamples = static_cast<std::uint32_t>(
            std::max(0.0f, durationMs * sampleRate_ / 1000.0f));
        voices_[selected].setPitchTransition(initialOffset, transitionSamples);
        lastNote_[pool] = note;
        hasLastNote_[pool] = true;
        age_[selected] = ++ageCounter_;
    };

    if (performanceMode_ == CZ1PerformanceMode::ToneMix) {
        if (tone1Enabled_)
            allocate(0u, ToneMixVoiceCount, tone_, hasTone_, tone1Gain_);
        if (tone2Enabled_)
            allocate(VoiceCount / 2u, VoiceCount / 2u + ToneMixVoiceCount,
                     secondaryTone_, hasSecondaryTone_, tone2Gain_);
    } else if (performanceMode_ == CZ1PerformanceMode::KeySplit) {
        const std::uint8_t splitMidiNote = static_cast<std::uint8_t>(23u + splitPoint_);
        if (note <= splitMidiNote) {
            if (tone1Enabled_)
                allocate(0u, VoiceCount / 2u, tone_, hasTone_, tone1Gain_);
        } else if (tone2Enabled_) {
            allocate(VoiceCount / 2u, VoiceCount, secondaryTone_, hasSecondaryTone_, tone2Gain_);
        }
    } else if (tone1Enabled_) {
        allocate(0u, VoiceCount, tone_, hasTone_, tone1Gain_);
    }
}

void Synth::noteOff(std::uint8_t note) noexcept {
    for (std::size_t i = 0; i < voices_.size(); ++i) {
        auto& voice = voices_[i];
        if (!voice.active() || voice.note() != note) continue;
        const bool splitZoneEnabled = performanceMode_ != CZ1PerformanceMode::KeySplit ||
            (i < VoiceCount / 2u ? lowerSustainEnabled_ : upperSustainEnabled_);
        if (sustainPedal_ && splitZoneEnabled) voice.deferNoteOff();
        else voice.noteOff();
    }
}

void Synth::allNotesOff() noexcept {
    for (std::size_t i = 0; i < voices_.size(); ++i) {
        auto& voice = voices_[i];
        if (!voice.active()) continue;
        const bool splitZoneEnabled = performanceMode_ != CZ1PerformanceMode::KeySplit ||
            (i < VoiceCount / 2u ? lowerSustainEnabled_ : upperSustainEnabled_);
        if (sustainPedal_ && splitZoneEnabled) voice.deferNoteOff();
        else voice.noteOff();
    }
}

void Synth::panic() noexcept {
    sustainPedal_ = false;
    hasLastNote_.fill(false);
    for (auto& voice : voices_) voice.kill();
    age_.fill(0);
}

float Synth::process() noexcept {
    float mix = 0.0f;
    for (auto& voice : voices_) mix += voice.process();
    return std::clamp(mix * 0.25f * midiVolume_ * midiExpression_ * masterVolume_, -1.0f, 1.0f);
}

void Synth::processStereo(float& left, float& right) noexcept {
    constexpr float twoPi = 6.2831853071795864769f;
    constexpr float baseDelayMs = 18.0f;

    auto applyChorus = [=](float dry, ChorusState& state, bool enabled,
                          float& outLeft, float& outRight) noexcept {
        const float lfoLeft = std::sin(state.phase);
        const float lfoRight = std::sin(state.phase + twoPi * 0.5f);
        const float baseDelay = state.sampleRate * (baseDelayMs / 1000.0f);
        const float delayLeft = baseDelay + state.depthSamples * lfoLeft;
        const float delayRight = baseDelay + state.depthSamples * lfoRight;
        state.left[state.writeIndex] = dry;
        state.right[state.writeIndex] = dry;

        auto readDelay = [&state](const std::array<float, ChorusState::BufferSize>& buffer,
                                  float delaySamples) noexcept {
            float position = static_cast<float>(state.writeIndex) - delaySamples;
            while (position < 0.0f) position += static_cast<float>(ChorusState::BufferSize);
            const auto index0 = static_cast<std::size_t>(position) &
                                (ChorusState::BufferSize - 1u);
            const auto index1 = (index0 + 1u) & (ChorusState::BufferSize - 1u);
            const float fraction = position -
                static_cast<float>(static_cast<std::size_t>(position));
            return buffer[index0] + (buffer[index1] - buffer[index0]) * fraction;
        };

        const float wetLeft = readDelay(state.left, delayLeft);
        const float wetRight = readDelay(state.right, delayRight);
        if (enabled) {
            outLeft = dry * (1.0f - state.mix) + wetLeft * state.mix;
            outRight = dry * (1.0f - state.mix) + wetRight * state.mix;
        } else {
            outLeft = outRight = dry;
        }
        state.writeIndex = (state.writeIndex + 1u) & (ChorusState::BufferSize - 1u);
        state.phase += twoPi * state.rateHz / state.sampleRate;
        if (state.phase >= twoPi) state.phase -= twoPi;
    };

    if (performanceMode_ == CZ1PerformanceMode::Normal) {
        const float dry = process();
        applyChorus(dry, chorus_, chorus_.enabled, left, right);
        return;
    }

    float tone1 = 0.0f;
    float tone2 = 0.0f;
    for (std::size_t i = 0; i < VoiceCount / 2u; ++i)
        tone1 += voices_[i].process();
    for (std::size_t i = VoiceCount / 2u; i < VoiceCount; ++i)
        tone2 += voices_[i].process();
    const float gain = 0.25f * midiVolume_ * midiExpression_ * masterVolume_;
    tone1 = std::clamp(tone1 * gain, -1.0f, 1.0f);
    tone2 = std::clamp(tone2 * gain, -1.0f, 1.0f);

    float left1 = 0.0f, right1 = 0.0f;
    float left2 = 0.0f, right2 = 0.0f;
    const bool chorus1 = performanceChorusConfigured_
        ? tone1ChorusEnabled_ : chorus_.enabled;
    const bool chorus2 = performanceChorusConfigured_
        ? tone2ChorusEnabled_ : chorus_.enabled;
    applyChorus(tone1, chorus_, chorus1, left1, right1);
    applyChorus(tone2, chorusTone2_, chorus2, left2, right2);
    left = std::clamp(left1 + left2, -1.0f, 1.0f);
    right = std::clamp(right1 + right2, -1.0f, 1.0f);
}

std::size_t Synth::activeVoiceCount() const noexcept {
    return static_cast<std::size_t>(std::count_if(
        voices_.begin(), voices_.end(),
        [](const Voice& voice) { return voice.active(); }));
}

std::size_t Synth::deferredVoiceCount() const noexcept {
    return static_cast<std::size_t>(std::count_if(
        voices_.begin(), voices_.end(),
        [](const Voice& voice) { return voice.active() && voice.sustainDeferred(); }));
}

} // namespace minicz
