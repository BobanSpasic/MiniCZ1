#include "minicz/synth.h"

#include <algorithm>
#include <cmath>

namespace minicz {

void Synth::setSampleRate(float sampleRate) noexcept {
    for (auto& voice : voices_) voice.setSampleRate(sampleRate);
}

void Synth::setVoiceParameters(const VoiceParameters& parameters) noexcept {
    parameters_ = parameters;
    for (auto& voice : voices_) voice.setParameters(parameters_);
}

void Synth::setTone(const CZ1Tone& tone) noexcept {
    tone_ = tone;
    hasTone_ = true;
    programBank_.set(currentProgram_, tone);
    for (auto& voice : voices_) voice.setTone(tone_);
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
    for (auto& voice : voices_) voice.setTone(tone_);
    return true;
}

bool Synth::hasProgram(std::uint8_t program) const noexcept {
    return programBank_.has(program);
}

bool Synth::currentToneName(char* output, std::size_t capacity) const noexcept {
    if (output == nullptr || capacity == 0u) return false;
    output[0] = '\\0';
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
    output[length] = '\\0';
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

void Synth::setModulationWheel(std::uint8_t value) noexcept {
    modulationWheel_ = static_cast<float>(value) / 127.0f;
    for (auto& voice : voices_) voice.setModulationWheel(modulationWheel_);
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

void Synth::setSustainPedal(bool pressed) noexcept {
    if (sustainPedal_ == pressed) return;
    sustainPedal_ = pressed;
    if (!sustainPedal_) {
        for (auto& voice : voices_) voice.releaseSustain();
    }
}

void Synth::noteOn(std::uint8_t note, std::uint8_t velocity) noexcept {
    if (velocity == 0) {
        noteOff(note);
        return;
    }

    std::size_t selected = VoiceCount;
    for (std::size_t i = 0; i < VoiceCount; ++i) {
        if (!voices_[i].active()) {
            selected = i;
            break;
        }
    }

    if (selected == VoiceCount) {
        selected = 0;
        for (std::size_t i = 1; i < VoiceCount; ++i) {
            if (age_[i] < age_[selected]) selected = i;
        }
    }

    voices_[selected].setParameters(parameters_);
    voices_[selected].setPitchBend(pitchBendSemitones_);
    voices_[selected].setModulationWheel(modulationWheel_);
    if (hasTone_) voices_[selected].setTone(tone_);
    voices_[selected].noteOn(note, static_cast<float>(velocity) / 127.0f);
    age_[selected] = ++ageCounter_;
}

void Synth::noteOff(std::uint8_t note) noexcept {
    for (auto& voice : voices_) {
        if (voice.active() && voice.note() == note) {
            if (sustainPedal_) voice.deferNoteOff();
            else voice.noteOff();
        }
    }
}

void Synth::allNotesOff() noexcept {
    for (auto& voice : voices_) {
        if (!voice.active()) continue;
        if (sustainPedal_) voice.deferNoteOff();
        else voice.noteOff();
    }
}

void Synth::panic() noexcept {
    sustainPedal_ = false;
    for (auto& voice : voices_) voice.kill();
    age_.fill(0);
}

float Synth::process() noexcept {
    float mix = 0.0f;
    for (auto& voice : voices_) mix += voice.process();
    return std::clamp(mix * 0.25f * midiVolume_ * midiExpression_ * masterVolume_, -1.0f, 1.0f);
}

std::size_t Synth::activeVoiceCount() const noexcept {
    return static_cast<std::size_t>(std::count_if(
        voices_.begin(), voices_.end(),
        [](const Voice& voice) { return voice.active(); }));
}

} // namespace minicz
