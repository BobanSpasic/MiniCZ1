#include "minicz/envelope.h"
#include "minicz/cz1_tone.h"
#include "minicz/pd_oscillator.h"
#include "minicz/voice.h"
#include "minicz/synth.h"

#include <cmath>
#include <cstdlib>
#include <iostream>

namespace {
void require(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(1);
    }
}
}

int main() {
    // Casio low-nibble-first known vector: logical 0xA4 -> 0x04, 0x0A.
    const std::uint8_t knownIn[] = {0xA4, 0x12, 0x5C, 0x08};
    std::uint8_t knownEncoded[8]{};
    require(minicz::CZ1NibbleCodec::encode(knownIn, 4, knownEncoded, sizeof(knownEncoded)),
            "CZ nibble encoder should accept valid input");
    const std::uint8_t expected[] = {0x04,0x0A, 0x02,0x01, 0x0C,0x05, 0x08,0x00};
    for (unsigned i = 0; i < 8; ++i)
        require(knownEncoded[i] == expected[i], "CZ nibble order must be low nibble first");
    std::uint8_t knownDecoded[4]{};
    require(minicz::CZ1NibbleCodec::decode(knownEncoded, sizeof(knownEncoded),
            knownDecoded, sizeof(knownDecoded)), "CZ nibble decoder should accept valid input");
    for (unsigned i = 0; i < 4; ++i)
        require(knownDecoded[i] == knownIn[i], "CZ nibble codec must round-trip bytes");
    const std::uint8_t invalidNibble[] = {0x10, 0x00};
    require(!minicz::CZ1NibbleCodec::decode(invalidNibble, sizeof(invalidNibble),
            knownDecoded, sizeof(knownDecoded)), "CZ decoder must reject non-nibble MIDI data");
    require(!minicz::CZ1NibbleCodec::decode(expected, 7, knownDecoded, sizeof(knownDecoded)),
            "CZ decoder must reject odd payload lengths");

    // Kasploosh's published example: Sine-Pulse + Pulse, DoubleSaw window,
    // Ring-1 modulation, normal (non-special) output.
    const std::uint8_t hiddenBytes[] = {0x0B, 0x08, 0x00, 0x06};
    minicz::CZ1WaveConfig hidden{};
    require(minicz::decodeCZ1WaveConfig(hiddenBytes, hidden),
            "CZ waveform control must decode directly from four SysEx nibbles");
    require(hidden.raw == 0x8B60u, "CZ waveform control word byte order");
    require(hidden.line1 == minicz::CZ1Wave::SinePulse, "hidden wave 1 code");
    require(hidden.line2 == minicz::CZ1Wave::Pulse, "hidden wave 2 code");
    require(hidden.line2Enabled, "second line enable bit");
    require(hidden.window == minicz::CZ1Window::DoubleSaw, "DoubleSaw window code");
    require(hidden.modulation == minicz::CZ1Modulation::Ring1, "Ring-1 modulation code");
    require(!hidden.specialModulationOutput, "normal modulation output bit");
    const auto special = minicz::CZ1WaveConfig::decode(0x8B64u);
    require(special.specialModulationOutput, "special mode must be independently decoded");
    require(special.reserved == 0u, "reserved bits retained");
    const auto aliases = minicz::CZ1WaveConfig::decode(0x8D80u);
    require(aliases.window == minicz::CZ1Window::DoubleSawAlias6,
            "window alias code must not be discarded");

    minicz::PdOscillator osc;
    osc.setSampleRate(48000.0f);
    osc.setFrequency(440.0f);
    osc.setDistortion(0.8f);
    for (unsigned waveform = 0; waveform < 8; ++waveform) {
        osc.setWaveform(static_cast<minicz::PdWaveform>(waveform));
        osc.reset();
        for (int i = 0; i < 48000; ++i) {
            require(std::isfinite(osc.process()), "oscillator output must remain finite");
            require(osc.phase() >= 0.0f && osc.phase() < 1.0f,
                    "oscillator phase must remain normalized");
        }
    }

    minicz::Envelope env;
    env.setSampleRate(1000.0f);
    env.setStage(0, 0.01f, 1.0f);
    env.setStage(1, 0.02f, 0.5f);
    env.setStage(7, 0.01f, 0.0f);
    env.setSustainStage(1);
    env.noteOn();
    for (int i = 0; i < 40; ++i) env.process();
    require(env.active(), "envelope should hold at sustain");
    env.noteOff();
    for (int i = 0; i < 20; ++i) env.process();
    require(!env.active(), "envelope should finish release");

    minicz::Voice voice;
    voice.setSampleRate(48000.0f);
    minicz::VoiceParameters parameters;
    parameters.lineA.pitchDepthSemitones = 12.0f;
    parameters.lineB.pitchDepthSemitones = -12.0f;
    voice.setParameters(parameters);
    voice.noteOn(60, 0.9f);
    bool nonZero = false;
    for (int i = 0; i < 2048; ++i) {
        const float sample = voice.process();
        require(std::isfinite(sample), "voice output must remain finite");
        nonZero = nonZero || std::fabs(sample) > 1.0e-6f;
    }
    require(nonZero, "voice should produce audible non-zero samples");
    voice.noteOff();

    minicz::Synth synth;
    synth.setSampleRate(48000.0f);
    for (std::uint8_t note = 48; note < 65; ++note)
        synth.noteOn(note, 100);
    require(synth.activeVoiceCount() == minicz::Synth::VoiceCount,
            "allocator must cap active voices at sixteen");
    bool synthNonZero = false;
    for (int i = 0; i < 512; ++i) {
        const float sample = synth.process();
        require(std::isfinite(sample), "polyphonic mix must remain finite");
        synthNonZero = synthNonZero || std::fabs(sample) > 1.0e-6f;
    }
    require(synthNonZero, "polyphonic synth should produce non-zero output");
    synth.panic();
    require(synth.activeVoiceCount() == 0, "panic must stop all voices");

    std::cout << "MiniCZ1 engine smoke tests passed\n";
    return 0;
}
