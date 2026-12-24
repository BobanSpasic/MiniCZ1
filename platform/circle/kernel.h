#pragma once

#include <circle_stdlib_app.h>
#include <circle/sound/pwmsoundbasedevice.h>
#include <circle/serial.h>
#include "minicz/midi_parser.h"
#include "minicz/cz1_sysex.h"

#ifndef MINICZ1_DIN_UART_DEVICE
#define MINICZ1_DIN_UART_DEVICE 0
#endif
#include "minicz/synth.h"

class CKernel : public CStdlibAppStdio {
public:
    CKernel();
    CStdlibApp::TShutdownMode Run();

private:
    static constexpr unsigned SampleRate = 48000;
    static constexpr unsigned FramesPerBlock = 128;
    static constexpr unsigned QueueFrames = 512;

    static void midiEventHandler(void* context, const minicz::MidiEvent& event) noexcept;
    void pollDINMidiInput() noexcept;

    CPWMSoundBaseDevice mSound;
    CSerialDevice mDINSerial;
    minicz::MidiParser mMidiParser;
    minicz::CZ1Tone mReceivedTone;
    bool mDINReady;
    bool mHasReceivedTone;
    minicz::Synth mSynth;
    int16_t mPcm[FramesPerBlock * 2];
};
