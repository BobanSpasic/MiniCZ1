#pragma once

#include <circle_stdlib_app.h>
#include <circle/sound/pwmsoundbasedevice.h>
#include <circle/sound/i2ssoundbasedevice.h>
#include <circle/sound/soundbasedevice.h>
#include <circle/serial.h>
#include <circle/i2cmaster.h>
#include "minicz/config.h"
#include "minicz/midi_parser.h"
#include "minicz/cz1_sysex.h"
#include "minicz/synth.h"

class CKernel : public CStdlibAppStdio {
public:
    CKernel();
    CStdlibApp::TShutdownMode Run();

private:
    static constexpr unsigned FramesPerBlock = 128;
    static constexpr unsigned QueueFrames = 512;

    static void midiEventHandler(void* context, const minicz::MidiEvent& event) noexcept;
    void pollDINMidiInput() noexcept;
    void loadRuntimeConfig() noexcept;

    CSoundBaseDevice* mSound;
    CSerialDevice* mDINSerial;
    CI2CMaster* mI2CMaster;
    minicz::MidiParser mMidiParser;
    minicz::CZ1Tone mReceivedTone;
    bool mDINReady;
    bool mHasReceivedTone;
    minicz::RuntimeConfig mConfig;
    minicz::Synth mSynth;
    int16_t mPcm[FramesPerBlock * 2];
};
