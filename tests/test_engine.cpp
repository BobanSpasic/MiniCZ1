#include "minicz/envelope.h"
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
