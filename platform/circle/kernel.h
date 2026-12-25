#pragma once

#include <circle_stdlib_app.h>
#include <circle/sound/pwmsoundbasedevice.h>
#include <circle/sound/i2ssoundbasedevice.h>
#include <circle/sound/soundbasedevice.h>
#include <circle/serial.h>
#include <circle/i2cmaster.h>
#include <circle/gpiopin.h>
#include <display/hd44780device.h>
#include "minicz/config.h"
#include "minicz/midi_parser.h"
#include "minicz/cz1_sysex.h"
#include "minicz/synth.h"

class CKernel : public CStdlibAppStdio {
public:
    CKernel();
    CStdlibApp::TShutdownMode Run();

private:
    static constexpr unsigned MaxChunkWords = 4096;

    static void midiEventHandler(void* context, const minicz::MidiEvent& event) noexcept;
    void pollDINMidiInput() noexcept;
    void loadRuntimeConfig() noexcept;
    void loadToneBank() noexcept;
    bool saveToneBank() noexcept;
    bool initializeControlSurface() noexcept;
    void pollControls() noexcept;
    void updateDisplay() noexcept;
    void stepProgram(int direction) noexcept;
    void adjustMasterVolume(int direction) noexcept;

    CSoundBaseDevice* mSound;
    CSerialDevice* mDINSerial;
    CI2CMaster* mI2CMaster;
    CHD44780Device* mLCD;
    CGPIOPin mEncoderA;
    CGPIOPin mEncoderB;
    CGPIOPin mEncoderButton;
    minicz::MidiParser mMidiParser;
    minicz::CZ1Tone mReceivedTone;
    bool mDINReady;
    bool mHasReceivedTone;
    minicz::RuntimeConfig mConfig;
    minicz::Synth mSynth;
    unsigned mChunkWords;
    int mEncoderState;
    int mEncoderAccumulator;
    bool mButtonWasPressed;
    bool mLongPressHandled;
    bool mVolumeEditMode;
    u64 mButtonDownTick;
    u64 mLastButtonTick;
    int16_t mPcm[MaxChunkWords];
};
