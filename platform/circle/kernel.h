#pragma once

#include <circle_stdlib_app.h>
#include <circle/sound/pwmsoundbasedevice.h>
#include <circle/sound/i2ssoundbasedevice.h>
#include <circle/sound/soundbasedevice.h>
#include <circle/serial.h>
#include <circle/i2cmaster.h>
#include <circle/gpiopin.h>
#include <circle/devicenameservice.h>
#include <circle/usb/usbhcidevice.h>
#include <circle/usb/usbmidi.h>
#include <display/hd44780device.h>
#include "minicz/config.h"
#include "minicz/audio_output.h"
#include "minicz/midi_parser.h"
#include "minicz/cz1_sysex.h"
#include "minicz/cz1_vibrato.h"
#include "minicz/synth.h"
#include "minicz/operation_memory.h"

class CKernel : public CStdlibAppStdio {
public:
    CKernel();
    CStdlibApp::TShutdownMode Run();

private:
    static constexpr unsigned MaxChunkWords = 4096;

    static void midiEventHandler(void* context, const minicz::MidiEvent& event) noexcept;
    struct USBMidiInputContext {
        CKernel* owner = nullptr;
        minicz::MidiParser parser;
    };
    static void usbMidiPacketHandler(unsigned cable, u8* packet, unsigned length,
                                     unsigned device, void* context) noexcept;
    void pollUSBMidiDevices() noexcept;
    bool sendCurrentToneDump() noexcept;
    void pollDINMidiInput() noexcept;
    void loadRuntimeConfig() noexcept;
    void loadToneBank() noexcept;
    void scanVoiceBanks() noexcept;
    bool loadSelectedVoiceBank() noexcept;
    bool saveToneBank() noexcept;
    void loadOperationMemory() noexcept;
    bool saveOperationMemory() noexcept;
    bool captureOperationMemory(minicz::CZ1OperationMemory& operation) const noexcept;
    bool applyOperationMemory(const minicz::CZ1OperationMemory& operation) noexcept;
    bool initializeControlSurface() noexcept;
    void pollControls() noexcept;
    void updateDisplay() noexcept;
    void stepProgram(int direction) noexcept;
    void adjustMasterVolume(int direction) noexcept;
    void adjustPerformanceParameter(int direction) noexcept;
    void commitPerformanceEdit() noexcept;

    CSoundBaseDevice* mSound;
    CSerialDevice* mDINSerial;
    CUSBHCIDevice* mUSBHost;
    CUSBMIDIDevice* mUSBMidi[4];
    USBMidiInputContext mUSBMidiInputs[4];
    CI2CMaster* mI2CMaster;
    CHD44780Device* mLCD;
    CGPIOPin mEncoderA;
    CGPIOPin mEncoderB;
    CGPIOPin mEncoderButton;
    minicz::MidiParser mMidiParser;
    minicz::CZ1Tone mReceivedTone;
    bool mDINReady;
    bool mHasReceivedTone;
    static constexpr unsigned MaxVoiceBanks = 32;
    static constexpr unsigned VoiceBankNameBytes = 64;
    char mVoiceBankFiles[MaxVoiceBanks][VoiceBankNameBytes];
    unsigned mVoiceBankCount;
    unsigned mVoiceBankIndex;
    minicz::RuntimeConfig mConfig;
    // Live CZ performance state is loaded from operation memory/SysEx or edited on the panel.
    struct PerformanceState {
        bool chorusEnabled = false;
        std::uint8_t chorusRate = 34, chorusDepth = 64, chorusMix = 45;
        std::uint8_t performanceMode = 0, performanceTone2 = 2, splitPoint = 24;
        std::uint8_t tone1Level = 15, tone2Level = 15;
        bool tone1Enabled = true, tone2Enabled = true;
        std::uint8_t pitchBendRange = 3, afterTouchModDepth = 50, afterTouchAmpRange = 0;
        bool lowerSustainEnabled = true, upperSustainEnabled = true;
    } mPerformance;
    minicz::Synth mSynth;
    minicz::CZ1OperationMemoryBank mOperationBank;
    minicz::CZ1OperationMemory mCurrentOperation;
    bool mHasCurrentOperation;
    bool mPerformanceEditMode;
    bool mToneEditSecondary = false;
    std::uint8_t mToneEditEnvelope = 0;
    std::uint8_t mToneEditStage = 0;
    std::uint8_t mToneNameIndex = 0;
    std::uint8_t mToneEditLine = 0;
    std::uint8_t mEditorPage;
    unsigned mChunkWords;
    int mEncoderState;
    int mEncoderAccumulator;
    bool mButtonWasPressed;
    bool mLongPressHandled;
    bool mVolumeEditMode;
    u64 mButtonDownTick;
    u64 mLastButtonTick;
    int16_t mPcm[MaxChunkWords];
    minicz::AudioOutputStats mAudioStats;
    bool mAudioClipWarningIssued = false;
    bool mAudioNonFiniteWarningIssued = false;
    bool mAudioQueueWarningIssued = false;
    bool mAudioDeadlineWarningIssued = false;
    bool mAudioWriteWarningIssued = false;
};
