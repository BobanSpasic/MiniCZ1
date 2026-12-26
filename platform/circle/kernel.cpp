#include "kernel.h"
#include "minicz/audio_output.h"

#include <circle/timer.h>
#include <dirent.h>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <algorithm>

CKernel::CKernel()
: CStdlibAppStdio("MiniCZ1"),
  mSound(nullptr),
  mDINSerial(nullptr),
  mUSBHost(nullptr),
  mUSBMidi{},
  mUSBMidiInputs{},
  mI2CMaster(nullptr),
  mLCD(nullptr),
  mEncoderA(),
  mEncoderB(),
  mEncoderButton(),
  mMidiParser(),
  mReceivedTone(),
  mDINReady(false),
  mHasReceivedTone(false),
  mVoiceBankFiles{},
  mVoiceBankCount(0),
  mVoiceBankIndex(0),
  mConfig(),
  mSynth(),
  mOperationBank(),
  mCurrentOperation(),
  mHasCurrentOperation(false),
  mPerformanceEditMode(false),
  mEditorPage(0),
  mChunkWords(256),
  mEncoderState(0),
  mEncoderAccumulator(0),
  mButtonWasPressed(false),
  mLongPressHandled(false),
  mVolumeEditMode(false),
  mButtonDownTick(0),
  mLastButtonTick(0),
  mPcm{},
  mAudioStats{} {
    mSynth.setSampleRate(static_cast<float>(mConfig.sampleRate));
    mSynth.setMasterVolume(mConfig.masterVolume);
    mSynth.setAftertouchParameters(mPerformance.afterTouchModDepth, mPerformance.afterTouchAmpRange);
    mSynth.setChorusParameters(mPerformance.chorusEnabled, mPerformance.chorusRate,
                               mPerformance.chorusDepth, mPerformance.chorusMix);
    mChunkWords = mConfig.chunkSize;
}

void CKernel::loadRuntimeConfig() noexcept {
    const char* files[] = {"minidexed.ini", "minicz1.ini"};
    bool found = false;
    for (const char* name : files) {
        FILE* file = std::fopen(name, "r");
        if (file == nullptr) continue;
        found = true;
        char contents[4096];
        const std::size_t count = std::fread(contents, 1, sizeof(contents), file);
        const bool complete = std::feof(file) != 0;
        std::fclose(file);
        if (!complete) {
            mLogger.Write(GetKernelName(), LogWarning,
                          "%s exceeds 4095 bytes; ignoring this file", name);
            continue;
        }
        if (!minicz::parseRuntimeConfig(contents, count, mConfig)) {
            mLogger.Write(GetKernelName(), LogWarning,
                          "%s has invalid values; invalid entries ignored", name);
        } else {
            mLogger.Write(GetKernelName(), LogNotice,
                          "Loaded runtime settings from %s", name);
        }
    }
    if (!found) {
        mLogger.Write(GetKernelName(), LogNotice,
                      "No INI file found; using built-in defaults");
    }

    if (mConfig.audioDevice == minicz::AudioDevice::HDMI) {
        mLogger.Write(GetKernelName(), LogWarning,
                      "HDMI audio is not available in this Circle target; using PWM");
        mConfig.audioDevice = minicz::AudioDevice::Pwm;
    }
    mSynth.setSampleRate(static_cast<float>(mConfig.sampleRate));
    mSynth.setMasterVolume(mConfig.masterVolume);
    mSynth.setAftertouchParameters(mPerformance.afterTouchModDepth, mPerformance.afterTouchAmpRange);
    mSynth.setChorusParameters(mPerformance.chorusEnabled, mPerformance.chorusRate,
                               mPerformance.chorusDepth, mPerformance.chorusMix);
    mChunkWords = mConfig.chunkSize;
}

CStdlibApp::TShutdownMode CKernel::Run() {
    mLogger.Write(GetKernelName(), LogNotice, "MiniCZ1 Circle Pi 4 firmware starting");
    loadRuntimeConfig();
    if (mConfig.toneBankEnabled) loadToneBank();
    // External voice banks are browsed separately from the persistent internal bank.
    scanVoiceBanks();
    loadOperationMemory();
    mLogger.Write(GetKernelName(), LogNotice,
                  "Audio: %s at %u Hz, master volume %u/128",
                  mConfig.audioDevice == minicz::AudioDevice::I2S ? "I2S" : "PWM",
                  static_cast<unsigned>(mConfig.sampleRate),
                  static_cast<unsigned>(mConfig.masterVolume));

    if (mConfig.midiInputEnabled || mConfig.midiOutputEnabled) {
        mDINSerial = new CSerialDevice(0, FALSE, mConfig.dinUartDevice);
        mDINReady = mDINSerial->Initialize(mConfig.midiBaudRate, 8, 1,
                                           CSerialDevice::ParityNone);
    }
    mLogger.Write(GetKernelName(), mDINReady ? LogNotice : LogWarning,
                  "DIN MIDI UART%u: %s",
                  static_cast<unsigned>(mConfig.dinUartDevice),
                  mDINReady ? (mConfig.midiInputEnabled && mConfig.midiOutputEnabled
                      ? "31250 baud RX/TX active"
                      : mConfig.midiInputEnabled ? "31250 baud RX active" : "31250 baud TX active")
                      : ((mConfig.midiInputEnabled || mConfig.midiOutputEnabled)
                          ? "unavailable" : "disabled"));

    if (mConfig.usbMidiEnabled) {
        mUSBHost = new CUSBHCIDevice(&mInterrupt, CTimer::Get(), TRUE);
        if (mUSBHost == nullptr || !mUSBHost->Initialize(FALSE)) {
            mLogger.Write(GetKernelName(), LogWarning,
                          "USB MIDI host initialization failed; USB MIDI disabled");
            delete mUSBHost;
            mUSBHost = nullptr;
        } else {
            mLogger.Write(GetKernelName(), LogNotice,
                          "USB MIDI host initialized; connect class-compliant MIDI devices");
            pollUSBMidiDevices();
        }
    }

    if (mConfig.audioDevice == minicz::AudioDevice::I2S || mConfig.lcdEnabled) {
        // Bus 1 is the standard Pi 4 GPIO2/3 bus; other buses are configurable.
        mI2CMaster = new CI2CMaster(mConfig.i2cDevice);
        if (!mI2CMaster->Initialize()) {
            delete mI2CMaster;
            mI2CMaster = nullptr;
            mLogger.Write(GetKernelName(), LogWarning,
                          "I2C controller %u unavailable; LCD/DAC control disabled",
                          static_cast<unsigned>(mConfig.i2cDevice));
        }
        if (mConfig.dacI2cAddress != 0u && mI2CMaster == nullptr) {
            mLogger.Write(GetKernelName(), LogWarning,
                          "Configured DACI2CAddress requires I2C; falling back to PWM");
            mConfig.audioDevice = minicz::AudioDevice::Pwm;
        }
    }

    if (mConfig.lcdEnabled) initializeControlSurface();

    if (mConfig.audioDevice == minicz::AudioDevice::I2S) {
        // Circle probes PCM512x/WM8960 when I2C is available; address 0
        // permits automatic detection and PCM5102A operation without control.
        mSound = new CI2SSoundBaseDevice(&mInterrupt, mConfig.sampleRate,
                                         mChunkWords, FALSE,
                                         mI2CMaster, mConfig.dacI2cAddress);
    } else {
        mSound = new CPWMSoundBaseDevice(&mInterrupt, mConfig.sampleRate,
                                         mChunkWords);
    }
    if (!mSound->AllocateQueueFrames((mChunkWords / 2u) * 4u)) {
        mLogger.Write(GetKernelName(), LogPanic, "Cannot allocate audio queue");
        delete mSound;
        mSound = nullptr;
        delete mUSBHost;
        mUSBHost = nullptr;
        delete mDINSerial;
        mDINSerial = nullptr;
        delete mLCD;
        mLCD = nullptr;
        delete mI2CMaster;
        mI2CMaster = nullptr;
        return ShutdownHalt;
    }
    mSound->SetWriteFormat(SoundFormatSigned16, 2);

    while (mSound->GetQueueFramesAvail() + (mChunkWords / 2u) <= mSound->GetQueueSizeFrames()) {
        for (unsigned i = 0; i < (mChunkWords / 2u); ++i) {
            float leftSample = 0.0f, rightSample = 0.0f;
            mSynth.processStereo(leftSample, rightSample);
            minicz::convertStereoToPcm16(leftSample, rightSample,
                mConfig.channelsSwapped, &mPcm[2u * i], &mAudioStats);
        }
        if (mAudioStats.clippedSamples != 0u && !mAudioClipWarningIssued) {
            mLogger.Write(GetKernelName(), LogWarning,
                "Audio output clipped samples (observed peak %.3f); PCM output is limited to full scale",
                static_cast<double>(mAudioStats.peak));
            mAudioClipWarningIssued = true;
        }
        if (mAudioStats.nonFiniteSamples != 0u && !mAudioNonFiniteWarningIssued) {
            mLogger.Write(GetKernelName(), LogWarning,
                "Audio engine produced non-finite samples; affected PCM samples are replaced with silence");
            mAudioNonFiniteWarningIssued = true;
        }
        if (mSound->Write(mPcm, mChunkWords * sizeof(std::int16_t)) !=
            static_cast<int>(mChunkWords * sizeof(std::int16_t))) {
            mLogger.Write(GetKernelName(), LogWarning,
                          "Audio queue accepted a partial startup prefill chunk");
            break;
        }
    }

    if (!mSound->Start()) {
        mLogger.Write(GetKernelName(), LogPanic, "Cannot start audio output");
        delete mSound;
        mSound = nullptr;
        delete mDINSerial;
        mDINSerial = nullptr;
        delete mLCD;
        mLCD = nullptr;
        delete mI2CMaster;
        mI2CMaster = nullptr;
        return ShutdownHalt;
    }
    mLogger.Write(GetKernelName(), LogNotice, "%s stereo audio running",
                  mConfig.audioDevice == minicz::AudioDevice::I2S ? "I2S" : "PWM");
    const unsigned chunkFrames = mChunkWords / 2u;
    const std::uint64_t chunkDeadlineUs =
        (static_cast<std::uint64_t>(chunkFrames) * 1000000u) / mConfig.sampleRate;
    while (mSound->IsActive()) {
        pollDINMidiInput();
        pollUSBMidiDevices();
        pollControls();
        while (mSound->GetQueueFramesAvail() + chunkFrames <= mSound->GetQueueSizeFrames()) {
            const unsigned queuedFrames = mSound->GetQueueFramesAvail();
            if (queuedFrames < chunkFrames && !mAudioQueueWarningIssued) {
                mLogger.Write(GetKernelName(), LogWarning,
                    "Audio queue fell below one render chunk (%u/%u frames); check CPU load and ChunkSize",
                    queuedFrames, chunkFrames);
                mAudioQueueWarningIssued = true;
            }
            const u64 renderStartUs = CTimer::GetClockTicks64();
            for (unsigned i = 0; i < chunkFrames; ++i) {
                float leftSample = 0.0f, rightSample = 0.0f;
                mSynth.processStereo(leftSample, rightSample);
                minicz::convertStereoToPcm16(leftSample, rightSample,
                    mConfig.channelsSwapped, &mPcm[2u * i], &mAudioStats);
            }
            const u64 renderElapsedUs = CTimer::GetClockTicks64() - renderStartUs;
            if (renderElapsedUs > chunkDeadlineUs && !mAudioDeadlineWarningIssued) {
                mLogger.Write(GetKernelName(), LogWarning,
                    "Audio render chunk exceeded its %.2f ms deadline (%.2f ms); increase ChunkSize or reduce DSP load",
                    static_cast<double>(chunkDeadlineUs) / 1000.0,
                    static_cast<double>(renderElapsedUs) / 1000.0);
                mAudioDeadlineWarningIssued = true;
            }
            if (mAudioStats.clippedSamples != 0u && !mAudioClipWarningIssued) {
                mLogger.Write(GetKernelName(), LogWarning,
                    "Audio output clipped samples (observed peak %.3f); PCM output is limited to full scale",
                    static_cast<double>(mAudioStats.peak));
                mAudioClipWarningIssued = true;
            }
            if (mAudioStats.nonFiniteSamples != 0u && !mAudioNonFiniteWarningIssued) {
                mLogger.Write(GetKernelName(), LogWarning,
                    "Audio engine produced non-finite samples; affected PCM samples are replaced with silence");
                mAudioNonFiniteWarningIssued = true;
            }
            if (mSound->Write(mPcm, mChunkWords * sizeof(std::int16_t)) !=
                static_cast<int>(mChunkWords * sizeof(std::int16_t))) {
                if (!mAudioWriteWarningIssued) {
                    mLogger.Write(GetKernelName(), LogWarning,
                        "Audio queue rejected a render chunk; output may underrun");
                    mAudioWriteWarningIssued = true;
                }
                break;
            }
        }
    }
    mSound->Cancel();
    delete mSound;
    mSound = nullptr;
    delete mUSBHost;
    mUSBHost = nullptr;
    delete mDINSerial;
    mDINSerial = nullptr;
    delete mLCD;
    mLCD = nullptr;
    delete mI2CMaster;
    mI2CMaster = nullptr;
    return ShutdownHalt;
}

void CKernel::usbMidiPacketHandler(unsigned cable, u8* packet, unsigned length,
                                      unsigned device, void* context) noexcept {
    (void) device;
    if (cable != 0u || packet == nullptr || context == nullptr) return;
    USBMidiInputContext* input = static_cast<USBMidiInputContext*>(context);
    if (input->owner == nullptr || !input->owner->mConfig.midiInputEnabled) return;
    for (unsigned i = 0; i < length; ++i)
        input->parser.feedByte(packet[i], midiEventHandler, input->owner);
}

void CKernel::pollUSBMidiDevices() noexcept {
    if (mUSBHost == nullptr) return;
    if (!mUSBHost->UpdatePlugAndPlay()) return;
    CDeviceNameService* names = CDeviceNameService::Get();
    if (names == nullptr) return;
    for (unsigned i = 0; i < 4u; ++i) {
        CDevice* device = names->GetDevice("umidi", i + 1u, FALSE);
        CUSBMIDIDevice* midi = static_cast<CUSBMIDIDevice*>(device);
        if (midi == mUSBMidi[i]) continue;
        mUSBMidi[i] = midi;
        mUSBMidiInputs[i].owner = this;
        mUSBMidiInputs[i].parser.reset();
        if (midi != nullptr) {
            midi->RegisterPacketHandler(usbMidiPacketHandler, &mUSBMidiInputs[i]);
            mLogger.Write(GetKernelName(), LogNotice,
                          "USB MIDI device umidi%u connected (MIDI cable 0 enabled)",
                          i + 1u);
        } else {
            mLogger.Write(GetKernelName(), LogNotice,
                          "USB MIDI device umidi%u disconnected", i + 1u);
        }
    }
}

bool CKernel::sendCurrentToneDump() noexcept {
    if (!mConfig.sysexEnabled) {
        mLogger.Write(GetKernelName(), LogWarning,
                      "Tone SysEx transmit is disabled by SysExEnabled=0");
        return false;
    }
    if (!mConfig.midiOutputEnabled && !mConfig.usbMidiEnabled) {
        mLogger.Write(GetKernelName(), LogWarning,
                      "No MIDI output transport is enabled");
        return false;
    }
    minicz::CZ1Tone tone{};
    const bool toneAvailable = mToneEditSecondary
        ? mSynth.copyProgramTone(static_cast<std::uint8_t>(
              mPerformance.performanceTone2 - 1u), tone)
        : mSynth.copyCurrentTone(tone);
    if (!toneAvailable) {
        mLogger.Write(GetKernelName(), LogWarning,
                      "The selected primary/secondary tone is not available to transmit");
        return false;
    }
    std::array<std::uint8_t, 295u> frame{};
    std::size_t written = 0u;
    const std::uint8_t channel = mConfig.midiChannel == 0u
        ? 0u : static_cast<std::uint8_t>(mConfig.midiChannel - 1u);
    if (!minicz::CZ1SysEx::encodeToneDump(tone, channel,
            minicz::CZ1SysExFormat::Native144, 0x30u,
            frame.data(), frame.size(), written)) {
        mLogger.Write(GetKernelName(), LogWarning,
                      "Current tone could not be encoded as native CZ SysEx");
        return false;
    }

    bool sent = false;
    if (mConfig.midiOutputEnabled && mDINReady && mDINSerial != nullptr) {
        const int count = mDINSerial->Write(frame.data(), written);
        if (count == static_cast<int>(written)) sent = true;
        else mLogger.Write(GetKernelName(), LogWarning,
                           "DIN MIDI SysEx transmit failed (%d/%u bytes)",
                           count, static_cast<unsigned>(written));
    }
    if (mConfig.usbMidiEnabled) {
        for (unsigned i = 0; i < 4u; ++i) {
            if (mUSBMidi[i] != nullptr &&
                mUSBMidi[i]->SendPlainMIDI(0u, frame.data(),
                                           static_cast<unsigned>(written))) {
                sent = true;
            }
        }
    }
    mLogger.Write(GetKernelName(), sent ? LogNotice : LogWarning,
                  sent ? "Sent native 144-byte tone SysEx on available MIDI output(s)"
                       : "No ready MIDI output transport accepted the tone SysEx");
    return sent;
}

void CKernel::midiEventHandler(void* context, const minicz::MidiEvent& event) noexcept {
    CKernel* self = static_cast<CKernel*>(context);
    if (self == nullptr) return;
    if (event.type == minicz::MidiEventType::ChannelVoice) {
        const std::uint8_t channel = static_cast<std::uint8_t>((event.status & 0x0Fu) + 1u);
        if (self->mConfig.midiChannel != 0u &&
            channel != self->mConfig.midiChannel) return;
        const std::uint8_t kind = event.status & 0xF0u;
        if (kind == 0x90u) {
            if (event.data2 == 0u) self->mSynth.noteOff(event.data1);
            else self->mSynth.noteOn(event.data1, event.data2);
        } else if (kind == 0x80u) {
            self->mSynth.noteOff(event.data1);
        } else if (kind == 0xC0u) {
            if (event.data1 < 64u) {
                if (self->mSynth.selectProgram(event.data1)) {
                    if (self->mConfig.toneBankEnabled && !self->saveToneBank()) {
                        self->mLogger.Write(self->GetKernelName(), LogWarning,
                                            "Could not persist selected program");
                    }
                    self->updateDisplay();
                } else {
                    self->mLogger.Write(self->GetKernelName(), LogNotice,
                                        "MIDI Program Change %u ignored (tone slot empty)",
                                        static_cast<unsigned>(event.data1 + 1u));
                }
            } else if (self->mConfig.operationMemoryEnabled &&
                       self->mConfig.operationMemoryProgramChange) {
                const std::uint8_t slot = static_cast<std::uint8_t>(event.data1 - 64u);
                minicz::CZ1OperationMemory operation{};
                if (self->mOperationBank.get(slot, operation) &&
                    self->applyOperationMemory(operation)) {
                    const auto mode = operation.mode() == 1u
                        ? minicz::CZ1PerformanceMode::ToneMix
                        : operation.mode() == 2u
                            ? minicz::CZ1PerformanceMode::KeySplit
                            : minicz::CZ1PerformanceMode::Normal;
                    if (self->mSynth.setPerformance(mode, self->mPerformance.splitPoint,
                            self->mPerformance.tone1Level, self->mPerformance.tone2Level,
                            self->mPerformance.tone1Enabled, self->mPerformance.tone2Enabled)) {
                        self->mSynth.setSplitSustainEnabled(
                            self->mPerformance.lowerSustainEnabled,
                            self->mPerformance.upperSustainEnabled);
                        self->mOperationBank.setSelectedSlot(slot);
                        self->mConfig.operationMemorySlot = static_cast<std::uint8_t>(slot + 1u);
                        self->mLogger.Write(self->GetKernelName(), LogNotice,
                            "MIDI Program Change %u recalled operation memory %u",
                            static_cast<unsigned>(event.data1 + 1u),
                            static_cast<unsigned>(slot + 1u));
                        self->updateDisplay();
                    }
                } else {
                    self->mLogger.Write(self->GetKernelName(), LogNotice,
                        "MIDI Program Change %u ignored (operation memory empty/invalid)",
                        static_cast<unsigned>(event.data1 + 1u));
                }
            }
        } else if (kind == 0xD0u) {
            self->mSynth.setChannelAftertouch(event.data1);
        } else if (kind == 0xA0u) {
            self->mSynth.setPolyAftertouch(event.data1, event.data2);
        } else if (kind == 0xE0u) {
            const std::uint16_t value = static_cast<std::uint16_t>(event.data1) |
                (static_cast<std::uint16_t>(event.data2) << 7u);
            const float bend = (static_cast<float>(value) - 8192.0f) *
                (static_cast<float>(self->mPerformance.pitchBendRange) / 8192.0f);
            self->mSynth.setPitchBend(bend);
        } else if (kind == 0xB0u && event.data1 == 1u) {
            self->mSynth.setModulationWheel(event.data2);
        } else if (kind == 0xB0u && event.data1 == 7u) {
            self->mSynth.setMidiVolume(event.data2);
        } else if (kind == 0xB0u && event.data1 == 11u) {
            self->mSynth.setMidiExpression(event.data2);
        } else if (kind == 0xB0u && event.data1 == 64u) {
            self->mSynth.setSustainPedal(event.data2 >= 64u);
        } else if (kind == 0xB0u && event.data1 == 121u) {
            self->mSynth.setSustainPedal(false);
            self->mSynth.setPitchBend(0.0f);
            self->mSynth.setModulationWheel(0u);
            self->mSynth.resetAftertouch();
            self->mSynth.setMidiVolume(127u);
            self->mSynth.setMidiExpression(127u);
        } else if (kind == 0xB0u && event.data1 == 123u) {
            self->mSynth.allNotesOff();
        } else if (kind == 0xB0u && event.data1 == 120u) {
            self->mSynth.panic();
        }
    } else if (event.type == minicz::MidiEventType::SysEx &&
               self->mConfig.sysexEnabled) {
        const minicz::CZ1SysExResult parsed =
            minicz::CZ1SysEx::parseToneDump(event.sysex, event.sysexLength);
        if (parsed.valid() &&
            (self->mConfig.midiChannel == 0u ||
             parsed.channel + 1u == self->mConfig.midiChannel)) {
            self->mReceivedTone = parsed.tone;
            self->mHasReceivedTone = true;
            if (parsed.slot == 0xFFu) {
                self->mSynth.setTone(parsed.tone);
            } else {
                if (!self->mSynth.storeProgramTone(parsed.slot, parsed.tone)) {
                    self->mLogger.Write(self->GetKernelName(), LogWarning,
                                        "Could not store CZ tone in requested slot %u",
                                        static_cast<unsigned>(parsed.slot + 1u));
                    return;
                }
                self->mSynth.selectProgram(parsed.slot);
            }
            if (self->mConfig.toneBankEnabled && !self->saveToneBank()) {
                self->mLogger.Write(self->GetKernelName(), LogWarning,
                                    "Could not persist tone bank to SD card");
            }
            self->updateDisplay();
            self->mLogger.Write(self->GetKernelName(), LogNotice,
                                "Received CZ tone into program %u (%s, MIDI channel %u)",
                                static_cast<unsigned>(self->mSynth.currentProgram() + 1u),
                                parsed.format == minicz::CZ1SysExFormat::Native144
                                    ? "144-byte native" : "128-byte legacy",
                                parsed.channel + 1u);
        } else {
            self->mLogger.Write(self->GetKernelName(), LogWarning,
                                "Rejected unsupported/invalid CZ SysEx tone frame");
        }
    }
}

void CKernel::loadToneBank() noexcept {
    constexpr std::size_t Size = minicz::CZ1ToneBank::SerializedSize;
    std::array<std::uint8_t, Size> bytes{};
    const char* paths[] = {"minicz1.bank", "minicz1.bank.tmp", "minicz1.bank.bak"};
    for (unsigned pathIndex = 0; pathIndex < 3u; ++pathIndex) {
        const char* path = paths[pathIndex];
        FILE* file = std::fopen(path, "rb");
        if (file == nullptr) continue;
        const std::size_t count = std::fread(bytes.data(), 1u, bytes.size(), file);
        const bool exact = count == bytes.size() && std::fgetc(file) == EOF;
        std::fclose(file);
        if (exact && mSynth.importToneBank(bytes.data(), bytes.size())) {
            mLogger.Write(GetKernelName(), LogNotice,
                          "Restored 64-slot tone bank from %s (program %u selected)",
                          path, static_cast<unsigned>(mSynth.currentProgram() + 1u));
            if (pathIndex == 1u && !saveToneBank())
                mLogger.Write(GetKernelName(), LogWarning,
                              "Recovered temporary tone bank but could not promote it");
            return;
        }
        mLogger.Write(GetKernelName(), LogWarning,
                      "Tone bank %s is invalid or incomplete; trying backup", path);
    }
    mLogger.Write(GetKernelName(), LogNotice,
                  "No valid tone bank found; waiting for incoming CZ tone dumps");
}


void CKernel::scanVoiceBanks() noexcept {
    mVoiceBankCount = 0u;
    mVoiceBankIndex = 0u;
    DIR* directory = opendir("voices");
    if (directory == nullptr) {
        mLogger.Write(GetKernelName(), LogNotice,
                      "Voice-bank directory voices/ is not present; create it on the SD card");
        return;
    }
    bool truncated = false;
    struct dirent* entry = nullptr;
    while ((entry = readdir(directory)) != nullptr) {
        const char* name = entry->d_name;
        if (name == nullptr || name[0] == '\0' || name[0] == '.') continue;
        const std::size_t length = std::strlen(name);
        if (length < 5u || length >= VoiceBankNameBytes) continue;
        const char* ext = name + length - 4u;
        if (ext[0] != '.' || (ext[1] != 's' && ext[1] != 'S') ||
            (ext[2] != 'y' && ext[2] != 'Y') || (ext[3] != 'x' && ext[3] != 'X')) continue;
        if (mVoiceBankCount >= MaxVoiceBanks) { truncated = true; continue; }
        std::memcpy(mVoiceBankFiles[mVoiceBankCount], name, length + 1u);
        ++mVoiceBankCount;
    }
    closedir(directory);
    // Sort the bounded list so browsing is deterministic across FAT directory layouts.
    auto lessIgnoreCase = [](const char* l, const char* r) noexcept {
        while (*l && *r) {
            char x=*l++, y=*r++;
            if (x>='A'&&x<='Z') x=static_cast<char>(x-'A'+'a');
            if (y>='A'&&y<='Z') y=static_cast<char>(y-'A'+'a');
            if (x!=y) return x<y;
        }
        return *l=='\0' && *r!='\0';
    };
    for (unsigned i=1u;i<mVoiceBankCount;++i) {
        char name[VoiceBankNameBytes];
        std::memcpy(name,mVoiceBankFiles[i],sizeof(name));
        unsigned j=i;
        while(j>0u && lessIgnoreCase(name,mVoiceBankFiles[j-1u])) {
            std::memcpy(mVoiceBankFiles[j],mVoiceBankFiles[j-1u],VoiceBankNameBytes);
            --j;
        }
        std::memcpy(mVoiceBankFiles[j],name,sizeof(name));
    }
    mLogger.Write(GetKernelName(), LogNotice,
                  "Found %u SysEx voice bank file(s) in voices/",mVoiceBankCount);
    if (truncated) {
        mLogger.Write(GetKernelName(), LogWarning,
                      "More than %u voice banks found; remaining files are not shown",
                      MaxVoiceBanks);
    }
}

bool CKernel::loadSelectedVoiceBank() noexcept {
    if (mVoiceBankCount==0u || mVoiceBankIndex>=mVoiceBankCount) {
        mLogger.Write(GetKernelName(),LogWarning,
                      "No SysEx voice banks found; copy .syx files into voices/");
        return false;
    }
    // Maximum concatenated bank: 64 direct native frames, 295 bytes per frame.
    // Static buffers keep this large temporary workspace off the bare-metal stack.
    static std::array<std::uint8_t,64u*295u> bytes{};
    static std::array<minicz::CZ1Tone,64u> tones{};
    char path[VoiceBankNameBytes+8u];
    const int n=std::snprintf(path,sizeof(path),"voices/%s",mVoiceBankFiles[mVoiceBankIndex]);
    if(n<0 || static_cast<std::size_t>(n)>=sizeof(path)) return false;
    FILE* file=std::fopen(path,"rb");
    if(!file) {
        mLogger.Write(GetKernelName(),LogWarning,"Cannot open voice bank %s",path);
        return false;
    }
    const std::size_t count=std::fread(bytes.data(),1u,bytes.size(),file);
    const int extra=std::fgetc(file);
    const bool complete=extra==EOF && std::feof(file)!=0;
    std::fclose(file);
    if(!complete) {
        mLogger.Write(GetKernelName(),LogWarning,
                      "%s exceeds the 64-tone import limit or could not be read completely",path);
        return false;
    }
    std::size_t toneCount=0u;
    if(!minicz::CZ1SysEx::parseToneBank(bytes.data(),count,tones.data(),tones.size(),toneCount)
       || toneCount==0u) {
        mLogger.Write(GetKernelName(),LogWarning,
                      "%s is not a valid concatenated CZ-1 tone bank",path);
        return false;
    }
    // File order maps to programs 1..N; higher slots are intentionally preserved.
    for(std::size_t i=0;i<toneCount;++i) {
        if(!mSynth.storeProgramTone(static_cast<std::uint8_t>(i),tones[i])) {
            mLogger.Write(GetKernelName(),LogWarning,"Could not import tone %u from %s",
                          static_cast<unsigned>(i+1u),path);
            return false;
        }
    }
    mSynth.selectProgram(0u);
    if(mConfig.toneBankEnabled && !saveToneBank()) {
        mLogger.Write(GetKernelName(),LogWarning,
                      "Loaded %s in memory but could not persist minicz1.bank",path);
        updateDisplay();
        return false;
    }
    mLogger.Write(GetKernelName(),LogNotice,"Loaded %u CZ tone(s) from %s into programs 1..%u",
                  static_cast<unsigned>(toneCount),path,static_cast<unsigned>(toneCount));
    updateDisplay();
    return true;
}

bool CKernel::saveToneBank() noexcept {
    constexpr std::size_t Size = minicz::CZ1ToneBank::SerializedSize;
    std::array<std::uint8_t, Size> bytes{};
    if (!mSynth.exportToneBank(bytes.data(), bytes.size())) return false;

    FILE* file = std::fopen("minicz1.bank.tmp", "wb");
    if (file == nullptr) return false;
    const bool written = std::fwrite(bytes.data(), 1u, bytes.size(), file) == bytes.size();
    const bool flushed = written && std::fflush(file) == 0;
    const bool closed = std::fclose(file) == 0;
    if (!written || !flushed || !closed) {
        std::remove("minicz1.bank.tmp");
        return false;
    }

    // Rotate the primary into the backup only if it is a valid bank.
    // This preserves a known-good backup when recovering from a corrupt primary.
    auto isValidBankFile = [](const char* path) noexcept {
        std::array<std::uint8_t, Size> candidateBytes{};
        FILE* candidateFile = std::fopen(path, "rb");
        if (candidateFile == nullptr) return false;
        const std::size_t count = std::fread(candidateBytes.data(), 1u, candidateBytes.size(), candidateFile);
        const bool exact = count == candidateBytes.size() && std::fgetc(candidateFile) == EOF;
        std::fclose(candidateFile);
        minicz::CZ1ToneBank candidateBank;
        return exact && candidateBank.decode(candidateBytes.data(), candidateBytes.size());
    };
    const bool primaryValid = isValidBankFile("minicz1.bank");
    const bool backupValid = isValidBankFile("minicz1.bank.bak");
    bool movedPrimary = false;
    if (primaryValid) {
        std::remove("minicz1.bank.bak");
        if (std::rename("minicz1.bank", "minicz1.bank.bak") != 0) {
            std::remove("minicz1.bank.tmp");
            return false;
        }
        movedPrimary = true;
    } else {
        // Keep the backup untouched when it is the only known-good copy.
        std::remove("minicz1.bank");
    }

    if (std::rename("minicz1.bank.tmp", "minicz1.bank") != 0) {
        if (movedPrimary) {
            std::remove("minicz1.bank");
            std::rename("minicz1.bank.bak", "minicz1.bank");
        }
        std::remove("minicz1.bank.tmp");
        return false;
    }
    return true;
}


bool CKernel::captureOperationMemory(
    minicz::CZ1OperationMemory& operation) const noexcept {
    operation = minicz::CZ1OperationMemory{};
    if (mPerformance.performanceMode > 2u) return false;
    operation.raw[0] = mPerformance.performanceMode;
    // New operation memories start with pitch effects disabled. These values
    // come from native operation-memory/SysEx data or the performance UI,
    // never from the hardware INI configuration.
    operation.raw[1] = 0u;
    operation.raw[2] = 0u;
    operation.raw[3] = 0u;
    operation.raw[4] = 0u;
    operation.raw[5] = 1u; // Modulation enabled in the current renderer.
    operation.raw[6] = mPerformance.pitchBendRange;
    operation.raw[7] = mPerformance.afterTouchModDepth;
    operation.raw[8] = mPerformance.afterTouchAmpRange;
    operation.raw[9] = mPerformance.performanceMode == 0u
        ? static_cast<std::uint8_t>(mPerformance.chorusEnabled ? 0u : 1u)
        : (mPerformance.performanceMode == 1u
            ? static_cast<std::uint8_t>(mPerformance.chorusEnabled ? 3u : 0u)
            : static_cast<std::uint8_t>(mPerformance.chorusEnabled ? 1u : 0u));
    operation.raw[10] = mPerformance.performanceMode;

    const std::uint8_t tone1 = mSynth.currentProgram();
    if (mPerformance.performanceMode == 0u) {
        operation.raw[11] = static_cast<std::uint8_t>(64u + tone1);
    } else if (mPerformance.performanceMode == 1u) {
        if (mPerformance.performanceTone2 < 1u || mPerformance.performanceTone2 > 64u ||
            !mSynth.hasProgram(static_cast<std::uint8_t>(mPerformance.performanceTone2 - 1u)))
            return false;
        operation.raw[11] = static_cast<std::uint8_t>(64u + tone1);
        operation.raw[12] = static_cast<std::uint8_t>(63u + mPerformance.performanceTone2);
        operation.raw[13] = mPerformance.tone1Level;
        operation.raw[14] = mPerformance.tone2Level;
        operation.raw[15] = 0x21u; // Fine value 30 is the neutral center of 0..60.
        operation.raw[16] = 0u; // Neutral Tone 2 octave/note offset.
    } else {
        if (mPerformance.performanceTone2 < 1u || mPerformance.performanceTone2 > 64u ||
            !mSynth.hasProgram(static_cast<std::uint8_t>(mPerformance.performanceTone2 - 1u)))
            return false;
        operation.raw[11] = mPerformance.chorusEnabled ? 1u : 0u; // UPPER effect flags.
        operation.raw[12] = 2u; // KEY SPLIT mode flag.
        operation.raw[13] = mPerformance.splitPoint;
        operation.raw[14] = static_cast<std::uint8_t>(64u + tone1); // LOWER program
        operation.raw[15] = static_cast<std::uint8_t>(63u + mPerformance.performanceTone2);
        operation.raw[16] = mPerformance.tone1Level;
        operation.raw[17] = mPerformance.tone2Level;
        operation.raw[18] = 0u;
        operation.raw[19] = 0u;
    }
    return operation.valid();
}

bool CKernel::applyOperationMemory(
    const minicz::CZ1OperationMemory& operation) noexcept {
    if (!operation.valid()) return false;
    mCurrentOperation = operation;
    mHasCurrentOperation = true;
    const std::uint8_t mode = operation.mode();
    const std::uint8_t tone1Number = mode == 2u ? operation.raw[14] : operation.raw[11];
    // Casio's operation-memory format numbers cartridge programs 0..63 and
    // internal programs 64..127. MiniCZ1 currently implements the 64 internal
    // slots, so translate the native 64..127 range to local bank indices.
    if (tone1Number < 64u || tone1Number > 127u) return false;
    const std::uint8_t tone1 = static_cast<std::uint8_t>(tone1Number - 64u);
    if (!mSynth.selectProgram(tone1)) return false;

    mPerformance.performanceMode = mode;
    const int glideMagnitude = static_cast<int>(operation.raw[4] & 0x3Fu);
    const std::int8_t glideNote = static_cast<std::int8_t>(
        (operation.raw[4] & 0x40u) != 0u ? -glideMagnitude : glideMagnitude);
    bool lowerPortamento = false;
    bool lowerGlide = false;
    bool upperPortamento = false;
    bool upperGlide = false;
    if (mode == 0u) {
        lowerPortamento = (operation.raw[9] & 0x08u) != 0u;
        lowerGlide = (operation.raw[9] & 0x10u) != 0u;
        upperPortamento = lowerPortamento;
        upperGlide = lowerGlide;
    } else {
        lowerPortamento = (operation.raw[9] & 0x10u) != 0u;
        lowerGlide = (operation.raw[9] & 0x20u) != 0u;
        if (mode == 1u) {
            upperPortamento = lowerPortamento;
            upperGlide = lowerGlide;
        } else {
            upperPortamento = (operation.raw[11] & 0x10u) != 0u;
            upperGlide = (operation.raw[11] & 0x20u) != 0u;
        }
    }
    mSynth.setModulationEnabled(operation.raw[5] != 0u);
    mSynth.setPitchEffectsByZone(lowerPortamento, lowerGlide,
                                 upperPortamento, upperGlide,
                                 operation.raw[1], operation.raw[2] != 0u,
                                 glideNote, operation.raw[3]);
    mPerformance.pitchBendRange = operation.raw[6];
    mPerformance.afterTouchModDepth = operation.raw[7];
    mPerformance.afterTouchAmpRange = operation.raw[8];
    bool tone1Chorus = false;
    bool tone2Chorus = false;
    if (mode == 0u) {
        tone1Chorus = tone2Chorus = (operation.raw[9] & 1u) == 0u;
    } else if (mode == 1u) {
        tone1Chorus = (operation.raw[9] & 1u) != 0u;
        tone2Chorus = (operation.raw[9] & 2u) != 0u;
    } else {
        tone1Chorus = (operation.raw[9] & 1u) != 0u;
        tone2Chorus = (operation.raw[11] & 1u) != 0u;
    }
    mPerformance.chorusEnabled = tone1Chorus || tone2Chorus;
    mSynth.setPerformanceChorus(tone1Chorus, tone2Chorus);
    mPerformance.tone1Enabled = true;
    mPerformance.tone2Enabled = true;
    mPerformance.tone1Level = 15u;
    mPerformance.tone2Level = 15u;

    if (mode == 1u) {
        const std::uint8_t tone2Number = operation.raw[12];
        if (tone2Number < 64u || tone2Number > 127u) return false;
        const std::uint8_t tone2 = static_cast<std::uint8_t>(tone2Number - 64u);
        minicz::CZ1Tone second{};
        if (!mSynth.copyProgramTone(tone2, second) ||
            !mSynth.setSecondaryTone(second)) return false;
        mPerformance.performanceTone2 = static_cast<std::uint8_t>(tone2 + 1u);
        mPerformance.tone1Level = operation.raw[13];
        mPerformance.tone2Level = operation.raw[14];
    } else if (mode == 2u) {
        const std::uint8_t tone2Number = operation.raw[15];
        if (tone2Number < 64u || tone2Number > 127u) return false;
        const std::uint8_t tone2 = static_cast<std::uint8_t>(tone2Number - 64u);
        minicz::CZ1Tone second{};
        if (!mSynth.copyProgramTone(tone2, second) ||
            !mSynth.setSecondaryTone(second)) return false;
        mPerformance.performanceTone2 = static_cast<std::uint8_t>(tone2 + 1u);
        mPerformance.splitPoint = operation.raw[13];
        mPerformance.tone1Level = operation.raw[16];
        mPerformance.tone2Level = operation.raw[17];
    }
    float tone1PitchOffset = 0.0f;
    float tone2PitchOffset = 0.0f;
    if (mode == 1u) {
        const std::uint8_t encoded = operation.raw[16];
        const float magnitude = static_cast<float>(encoded & 0x3Fu);
        tone2PitchOffset = (encoded & 0x40u) != 0u ? -magnitude : magnitude;
        const std::uint8_t fineCode = operation.raw[15];
        const float fineValue = static_cast<float>((fineCode >> 4u) * 15u +
                                                   (fineCode & 0x0Fu) - 1u);
        // The CZ-1's 0..60 fine field is treated as cents around center 30.
        tone2PitchOffset += (fineValue - 30.0f) * 0.01f;
    } else if (mode == 2u) {
        const auto octaveOffset = [](std::uint8_t encoded) noexcept {
            return encoded == 0x81u ? -12.0f :
                   encoded == 0x82u ? -24.0f : 0.0f;
        };
        tone1PitchOffset = octaveOffset(operation.raw[18]);
        tone2PitchOffset = octaveOffset(operation.raw[19]);
    }
    mSynth.setPerformancePitchOffsets(tone1PitchOffset, tone2PitchOffset);
    mSynth.setAftertouchParameters(mPerformance.afterTouchModDepth,
                                   mPerformance.afterTouchAmpRange);
    mSynth.setChorusParameters(mPerformance.chorusEnabled, mPerformance.chorusRate,
                               mPerformance.chorusDepth, mPerformance.chorusMix);
    const auto performanceMode = mode == 1u ? minicz::CZ1PerformanceMode::ToneMix :
        mode == 2u ? minicz::CZ1PerformanceMode::KeySplit : minicz::CZ1PerformanceMode::Normal;
    if (!mSynth.setPerformance(performanceMode, mPerformance.splitPoint,
            mPerformance.tone1Level, mPerformance.tone2Level,
            mPerformance.tone1Enabled, mPerformance.tone2Enabled)) return false;
    mSynth.setSplitSustainEnabled(mPerformance.lowerSustainEnabled,
                                  mPerformance.upperSustainEnabled);
    return true;
}

void CKernel::loadOperationMemory() noexcept {
    if (!mConfig.operationMemoryEnabled) return;
    constexpr std::size_t Size = minicz::CZ1OperationMemoryBank::SerializedSize;
    std::array<std::uint8_t, Size> bytes{};
    const char* paths[] = {"minicz1.ops", "minicz1.ops.tmp", "minicz1.ops.bak"};
    bool loaded = false;
    for (unsigned pathIndex = 0; pathIndex < 3u; ++pathIndex) {
        FILE* file = std::fopen(paths[pathIndex], "rb");
        if (file == nullptr) continue;
        const std::size_t count = std::fread(bytes.data(), 1u, bytes.size(), file);
        const bool exact = count == bytes.size() && std::fgetc(file) == EOF;
        std::fclose(file);
        if (exact && mOperationBank.decode(bytes.data(), bytes.size())) {
            loaded = true;
            if (pathIndex == 1u && !saveOperationMemory())
                mLogger.Write(GetKernelName(), LogWarning,
                              "Recovered temporary operation bank but could not promote it");
            break;
        }
        mLogger.Write(GetKernelName(), LogWarning,
                      "Operation bank %s is invalid; trying recovery copy", paths[pathIndex]);
    }

    const std::uint8_t slot = static_cast<std::uint8_t>(mConfig.operationMemorySlot - 1u);
    mOperationBank.setSelectedSlot(slot);
    if (loaded && !mConfig.operationMemoryWrite && mOperationBank.has(slot)) {
        minicz::CZ1OperationMemory operation{};
        if (mOperationBank.get(slot, operation) && applyOperationMemory(operation)) {
            mLogger.Write(GetKernelName(), LogNotice,
                          "Recalled CZ-1 operation memory %u (mode %u)",
                          static_cast<unsigned>(slot + 1u),
                          static_cast<unsigned>(operation.mode()));
            return;
        }
        mLogger.Write(GetKernelName(), LogWarning,
                      "Operation memory %u references unavailable tones; using NORMAL defaults",
                      static_cast<unsigned>(slot + 1u));
        return;
    }

    minicz::CZ1OperationMemory operation{};
    if (!captureOperationMemory(operation) ||
        !mOperationBank.set(slot, operation) ||
        !applyOperationMemory(operation)) {
        mLogger.Write(GetKernelName(), LogWarning,
                      "Could not initialize operation memory %u from neutral NORMAL state",
                      static_cast<unsigned>(slot + 1u));
        return;
    }
    if (!saveOperationMemory()) {
        mLogger.Write(GetKernelName(), LogWarning,
                      "Could not save operation memory bank to SD card");
        return;
    }
    mLogger.Write(GetKernelName(), LogNotice,
                  "Stored current INI performance settings in operation memory %u",
                  static_cast<unsigned>(slot + 1u));
}

bool CKernel::saveOperationMemory() noexcept {
    constexpr std::size_t Size = minicz::CZ1OperationMemoryBank::SerializedSize;
    std::array<std::uint8_t, Size> bytes{};
    if (!mOperationBank.encode(bytes.data(), bytes.size())) return false;
    FILE* file = std::fopen("minicz1.ops.tmp", "wb");
    if (file == nullptr) return false;
    const bool written = std::fwrite(bytes.data(), 1u, bytes.size(), file) == bytes.size();
    const bool flushed = written && std::fflush(file) == 0;
    const bool closed = std::fclose(file) == 0;
    if (!written || !flushed || !closed) {
        std::remove("minicz1.ops.tmp");
        return false;
    }

    auto validFile = [](const char* path) noexcept {
        std::array<std::uint8_t, Size> candidateBytes{};
        FILE* candidate = std::fopen(path, "rb");
        if (candidate == nullptr) return false;
        const std::size_t count = std::fread(candidateBytes.data(), 1u,
                                             candidateBytes.size(), candidate);
        const bool exact = count == candidateBytes.size() && std::fgetc(candidate) == EOF;
        std::fclose(candidate);
        minicz::CZ1OperationMemoryBank bank;
        return exact && bank.decode(candidateBytes.data(), candidateBytes.size());
    };

    const bool primaryValid = validFile("minicz1.ops");
    bool movedPrimary = false;
    if (primaryValid) {
        std::remove("minicz1.ops.bak");
        if (std::rename("minicz1.ops", "minicz1.ops.bak") != 0) {
            std::remove("minicz1.ops.tmp");
            return false;
        }
        movedPrimary = true;
    } else {
        std::remove("minicz1.ops");
    }
    if (std::rename("minicz1.ops.tmp", "minicz1.ops") != 0) {
        if (movedPrimary) {
            std::remove("minicz1.ops");
            std::rename("minicz1.ops.bak", "minicz1.ops");
        }
        std::remove("minicz1.ops.tmp");
        return false;
    }
    return true;
}

bool CKernel::initializeControlSurface() noexcept {
    if (mI2CMaster == nullptr) {
        mLogger.Write(GetKernelName(), LogWarning,
                      "LCD requested but I2C master is unavailable");
        return false;
    }
    if (mConfig.encoderPinA == mConfig.encoderPinB ||
        mConfig.encoderPinA == mConfig.encoderButtonPin ||
        mConfig.encoderPinB == mConfig.encoderButtonPin) {
        mLogger.Write(GetKernelName(), LogWarning,
                      "Rotary encoder pins must be three distinct GPIOs");
        return false;
    }

    mLCD = new CHD44780Device(mI2CMaster, mConfig.lcdI2cAddress,
                              mConfig.lcdColumns, mConfig.lcdRows);
    if (!mLCD->Initialize()) {
        mLogger.Write(GetKernelName(), LogWarning,
                      "HD44780 LCD at I2C address 0x%02X did not initialize",
                      static_cast<unsigned>(mConfig.lcdI2cAddress));
        delete mLCD;
        mLCD = nullptr;
        return false;
    }

    mEncoderA.AssignPin(mConfig.encoderPinA);
    mEncoderB.AssignPin(mConfig.encoderPinB);
    mEncoderButton.AssignPin(mConfig.encoderButtonPin);
    mEncoderA.SetMode(GPIOModeInputPullUp);
    mEncoderB.SetMode(GPIOModeInputPullUp);
    mEncoderButton.SetMode(GPIOModeInputPullUp);
    mEncoderState = static_cast<int>((mEncoderA.Read() << 1u) |
                                     mEncoderB.Read());
    mEncoderAccumulator = 0;
    mButtonWasPressed = false;
    mLongPressHandled = false;
    mVolumeEditMode = false;
    mButtonDownTick = 0;
    mLastButtonTick = 0;
    updateDisplay();
    mLogger.Write(GetKernelName(), LogNotice,
                  "HD44780 %ux%u ready; encoder GPIO %u/%u, button %u",
                  static_cast<unsigned>(mConfig.lcdColumns),
                  static_cast<unsigned>(mConfig.lcdRows),
                  static_cast<unsigned>(mConfig.encoderPinA),
                  static_cast<unsigned>(mConfig.encoderPinB),
                  static_cast<unsigned>(mConfig.encoderButtonPin));
    return true;
}

void CKernel::updateDisplay() noexcept {
    if (mLCD == nullptr) return;
    char line1[41];
    char line2[41];
    const unsigned columns = mConfig.lcdColumns;
    std::memset(line1, ' ', columns);
    std::memset(line2, ' ', columns);
    line1[columns] = '\0';
    line2[columns] = '\0';

    char label[41];
    if (mPerformanceEditMode) {
        static const char* pages[] = {
            "MASTER VOLUME", "OP MEMORY SLOT", "BEND RANGE", "AFTERTOUCH MOD",
            "AFTERTOUCH AMP", "PORTAMENTO TIME", "PORTAMENTO SWEEP",
            "GLIDE TIME", "GLIDE NOTE", "MODULATION", "PORTAMENTO", "GLIDE", "CHORUS",
            "PERFORMANCE MODE", "TONE 2 PROGRAM", "TONE 1 LEVEL", "TONE 2 LEVEL",
            "SPLIT POINT", "TONE 2 FINE", "TONE 2 COARSE", "LOWER OCTAVE", "UPPER OCTAVE",
            "UPPER PORTAMENTO", "UPPER GLIDE",
            "EDIT TONE", "LINE MODE", "TONE OCTAVE", "DETUNE SIGN",
            "DETUNE COARSE", "DETUNE FINE", "VIBRATO WAVE", "VIBRATO DELAY",
            "VIBRATO RATE", "VIBRATO DEPTH", "ENVELOPE SELECT", "ENVELOPE STAGE",
            "ENV RATE", "ENV LEVEL", "ENV END STAGE", "ENV SUSTAIN",
            "L1 WAVE 1", "L1 WAVE 2", "L1 WAVE 2 ENABLE", "L1 WINDOW",
            "MODULATION", "SPECIAL OUTPUT", "L2 WAVE 1", "L2 WAVE 2",
            "L2 WAVE 2 ENABLE", "L2 WINDOW", "TONE NAME CHAR", "TONE NAME VALUE",
            "EDIT LINE", "PITCH VELOCITY", "WAVE VELOCITY", "WAVE KEY FOLLOW",
            "AMP ATTENUATION", "AMP KEY FOLLOW", "AMP VELOCITY",
            "COPY LINE 1 > 2", "COPY LINE 2 > 1", "SEND TONE SYSEX",
            "LOAD VOICE BANK"
        };
        const unsigned page = mEditorPage < 63u ? mEditorPage : 0u;
        if (mCurrentOperation.mode() == 2u && page == 10u)
            std::snprintf(label, sizeof(label), "LOWER PORTAMENTO");
        else if (mCurrentOperation.mode() == 2u && page == 11u)
            std::snprintf(label, sizeof(label), "LOWER GLIDE");
        else
            std::snprintf(label, sizeof(label), "%s", pages[page]);
        std::memcpy(line1, label, std::min<std::size_t>(std::strlen(label), columns));
        unsigned value = 0u;
        if (page == 62u) value = mVoiceBankIndex;
        else if (page == 0u) value = mConfig.masterVolume;
        else if (page == 1u) value = mConfig.operationMemorySlot;
        else if (page == 24u) value = mToneEditSecondary ? 2u : 1u;
        else if (page >= 25u && page <= 58u) {
            minicz::CZ1Tone tone{};
            const std::uint8_t program = mToneEditSecondary
                ? static_cast<std::uint8_t>(mPerformance.performanceTone2 - 1u)
                : mSynth.currentProgram();
            if (mSynth.copyProgramTone(program, tone)) {
                const auto& raw = tone.raw;
                switch (page) {
                case 25u: value = raw[0] & 0x03u; break;
                case 26u: value = (raw[0] >> 2u) & 0x03u; break;
                case 27u: value = raw[1] ? 1u : 0u; break;
                case 28u: value = raw[3]; break;
                case 29u: value = raw[2] >> 2u; break;
                case 30u: value = (raw[4] & 0x20u) ? 3u : (raw[4] & 0x08u) ? 2u : (raw[4] & 0x04u) ? 1u : 0u; break;
                case 31u: value = raw[5]; break;
                case 32u: value = raw[8]; break;
                case 33u: value = raw[11]; break;
                case 34u: value = mToneEditEnvelope; break;
                case 35u: value = mToneEditStage; break;
                case 36u: {
                    static constexpr std::uint8_t base[2][3] = {{55u,38u,21u},{112u,95u,78u}};
                    const auto domain = static_cast<minicz::CZ1EnvelopeDomain>(mToneEditEnvelope % 3u);
                    const unsigned line = mToneEditEnvelope / 3u;
                    const std::uint8_t machine = raw[base[line][mToneEditEnvelope % 3u] + 2u * mToneEditStage] & 0x7Fu;
                    std::uint16_t human = 0u;
                    value = minicz::CZ1EnvelopeValueCodec::machineToHumanRate(domain, machine, human)
                        ? human : machine;
                    break;
                }
                case 37u: {
                    static constexpr std::uint8_t base[2][3] = {{55u,38u,21u},{112u,95u,78u}};
                    const auto domain = static_cast<minicz::CZ1EnvelopeDomain>(mToneEditEnvelope % 3u);
                    const unsigned line = mToneEditEnvelope / 3u;
                    const std::uint8_t machine = raw[base[line][mToneEditEnvelope % 3u] + 2u * mToneEditStage + 1u] & 0x7Fu;
                    std::uint16_t human = 0u;
                    value = minicz::CZ1EnvelopeValueCodec::machineToHumanLevel(domain, machine, human)
                        ? human : machine;
                    break;
                }
                case 38u: {
                    static constexpr std::uint8_t end[2][3] = {{54u,37u,20u},{111u,94u,77u}};
                    value = raw[end[mToneEditEnvelope / 3u][mToneEditEnvelope % 3u]] & 0x07u;
                    break;
                }
                case 39u: {
                    static constexpr std::uint8_t base[2][3] = {{55u,38u,21u},{112u,95u,78u}};
                    const unsigned line = mToneEditEnvelope / 3u;
                    const unsigned domain = mToneEditEnvelope % 3u;
                    value = (raw[base[line][domain] + 2u * mToneEditStage + 1u] & 0x80u) != 0u;
                    break;
                }
                case 40u: value = (static_cast<unsigned>(raw[14]) << 8u | raw[15]) >> 13u & 7u; break;
                case 41u: value = (static_cast<unsigned>(raw[14]) << 8u | raw[15]) >> 10u & 7u; break;
                case 42u: value = (raw[14] & 0x02u) != 0u; break;
                case 43u: value = (static_cast<unsigned>(raw[14]) << 8u | raw[15]) >> 6u & 7u; break;
                case 44u: value = (static_cast<unsigned>(raw[14]) << 8u | raw[15]) >> 3u & 7u; break;
                case 45u: value = (raw[15] & 0x04u) != 0u; break;
                case 46u: value = (static_cast<unsigned>(raw[71]) << 8u | raw[72]) >> 13u & 7u; break;
                case 47u: value = (static_cast<unsigned>(raw[71]) << 8u | raw[72]) >> 10u & 7u; break;
                case 48u: value = (raw[71] & 0x02u) != 0u; break;
                case 49u: value = (static_cast<unsigned>(raw[71]) << 8u | raw[72]) >> 6u & 7u; break;
                case 50u: value = mToneNameIndex; break;
                case 51u: value = raw[128u + mToneNameIndex]; break;
                case 52u: value = mToneEditLine + 1u; break;
                case 53u: value = 15u - (raw[54u + (mToneEditLine ? 57u : 0u)] >> 4u); break;
                case 54u: value = 15u - (raw[37u + (mToneEditLine ? 57u : 0u)] >> 4u); break;
                case 55u: value = raw[18u + (mToneEditLine ? 57u : 0u)]; break;
                case 56u: value = raw[16u + (mToneEditLine ? 57u : 0u)] >> 4u; break;
                case 57u: value = raw[16u + (mToneEditLine ? 57u : 0u)] & 0x0Fu; break;
                case 58u: value = 15u - (raw[20u + (mToneEditLine ? 57u : 0u)] >> 4u); break;
                default: break;
                }
            }
        } else if (mHasCurrentOperation) {
            switch (page) {
            case 2u: value = mCurrentOperation.raw[6]; break;
            case 3u: value = mCurrentOperation.raw[7]; break;
            case 4u: value = mCurrentOperation.raw[8]; break;
            case 5u: value = mCurrentOperation.raw[1]; break;
            case 6u: value = mCurrentOperation.raw[2]; break;
            case 7u: value = mCurrentOperation.raw[3]; break;
            case 8u: value = mCurrentOperation.raw[4] & 0x3Fu; break;
            case 9u: value = mCurrentOperation.raw[5]; break;
            case 10u: value = (mCurrentOperation.raw[9] & (mCurrentOperation.mode() == 0u ? 0x08u : 0x10u)) != 0u; break;
            case 11u: value = (mCurrentOperation.raw[9] & (mCurrentOperation.mode() == 0u ? 0x10u : 0x20u)) != 0u; break;
            case 12u: value = mPerformance.chorusEnabled ? 1u : 0u; break;
            case 13u: value = mCurrentOperation.mode(); break;
            case 14u: value = mPerformance.performanceTone2; break;
            case 15u: value = mCurrentOperation.mode() == 1u ? mCurrentOperation.raw[13] : mCurrentOperation.raw[16]; break;
            case 16u: value = mCurrentOperation.mode() == 1u ? mCurrentOperation.raw[14] : mCurrentOperation.raw[17]; break;
            case 17u: value = mCurrentOperation.raw[13]; break;
            case 18u: value = (mCurrentOperation.raw[15] >> 4u) * 15u + (mCurrentOperation.raw[15] & 0x0Fu) - 1u; break;
            case 19u: value = mCurrentOperation.raw[16] & 0x3Fu; break;
            case 20u: value = mCurrentOperation.raw[18] == 0x81u ? 1u : mCurrentOperation.raw[18] == 0x82u ? 2u : 0u; break;
            case 21u: value = mCurrentOperation.raw[19] == 0x81u ? 1u : mCurrentOperation.raw[19] == 0x82u ? 2u : 0u; break;
            case 22u: value = (mCurrentOperation.raw[11] & 0x10u) != 0u; break;
            case 23u: value = (mCurrentOperation.raw[11] & 0x20u) != 0u; break;
            default: break;
            }
        }
        if (page == 8u && mHasCurrentOperation && (mCurrentOperation.raw[4] & 0x40u))
            std::snprintf(label, sizeof(label), "-%u", value);
        else if (page == 1u)
            std::snprintf(label, sizeof(label), "%02u/64", value);
        else if (page == 0u)
            std::snprintf(label, sizeof(label), "%03u/128", value);
        else if (page == 6u || page == 9u || page == 10u || page == 11u || page == 12u)
            std::snprintf(label, sizeof(label), "%s", value ? "ON" : "OFF");
        else if (page == 13u)
            std::snprintf(label, sizeof(label), "%s", value == 1u ? "TONE MIX" : value == 2u ? "KEY SPLIT" : "NORMAL");
        else if (page == 14u)
            std::snprintf(label, sizeof(label), "%02u/64", value);
        else if (page == 15u || page == 16u)
            std::snprintf(label, sizeof(label), "%02u/15", value);
        else if (page == 17u)
            std::snprintf(label, sizeof(label), "%02u", value);
        else if (page == 18u)
            std::snprintf(label, sizeof(label), "%02u/60", value);
        else if (page == 19u)
            std::snprintf(label, sizeof(label), "%s%u", (mCurrentOperation.raw[16] & 0x40u) ? "-" : "+", value);
        else if (page == 20u || page == 21u)
            std::snprintf(label, sizeof(label), "%s", value == 0u ? "0" : value == 1u ? "-12" : "-24");
        else if (page >= 22u && page <= 23u)
            std::snprintf(label, sizeof(label), "%s", value ? "ON" : "OFF");
        else if (page == 24u)
            std::snprintf(label, sizeof(label), "TONE %u", value);
        else if (page == 25u)
            std::snprintf(label, sizeof(label), "%s", value == 1u ? "LINE 2 ONLY" : value == 2u ? "LINE1+1 PRIME" : value == 3u ? "DUAL LINE" : "LINE 1 ONLY");
        else if (page == 26u)
            std::snprintf(label, sizeof(label), "%s", value == 1u ? "+12" : value == 2u ? "-12" : "0");
        else if (page == 27u)
            std::snprintf(label, sizeof(label), "%s", value ? "NEGATIVE" : "POSITIVE");
        else if (page == 30u)
            std::snprintf(label, sizeof(label), "%s", value == 1u ? "SAW" : value == 2u ? "TRIANGLE" : value == 3u ? "REVERSE" : "SQUARE");
        else if (page == 34u)
            std::snprintf(label, sizeof(label), "%s", value == 0u ? "DCO LINE 1" : value == 1u ? "DCW LINE 1" : value == 2u ? "DCA LINE 1" : value == 3u ? "DCO LINE 2" : value == 4u ? "DCW LINE 2" : "DCA LINE 2");
        else if (page == 35u)
            std::snprintf(label, sizeof(label), "%u/8", value + 1u);
        else if (page == 39u || page == 42u || page == 45u)
            std::snprintf(label, sizeof(label), "%s", value ? "ON" : "OFF");
        else if (page >= 40u && page <= 41u)
            std::snprintf(label, sizeof(label), "WAVE %u", value);
        else if (page == 43u || page == 46u)
            std::snprintf(label, sizeof(label), "WINDOW %u", value);
        else if (page == 44u)
            std::snprintf(label, sizeof(label), "MOD %u", value);
        else if (page == 50u)
            std::snprintf(label, sizeof(label), "CHAR %u/16", value + 1u);
        else if (page == 51u)
            std::snprintf(label, sizeof(label), "%c (%u)",
                          value >= 32u && value <= 126u ? static_cast<int>(value) : '?', value);
        else if (page == 52u)
            std::snprintf(label, sizeof(label), "LINE %u", value);
        else if (page == 53u || page == 54u || page == 58u)
            std::snprintf(label, sizeof(label), "%02u/15", value);
        else if (page == 55u)
            std::snprintf(label, sizeof(label), "%02u/9", value);
        else if (page == 56u)
            std::snprintf(label, sizeof(label), "%02u/14", value);
        else if (page == 57u)
            std::snprintf(label, sizeof(label), "%02u/9", value);
        else if (page == 59u || page == 60u)
            std::snprintf(label, sizeof(label), "TURN TO COPY");
        else if (page == 61u)
            std::snprintf(label, sizeof(label), "PRESS TO SEND");
        else if (page == 62u) {
            if (mVoiceBankCount == 0u) std::snprintf(label, sizeof(label), "NO .SYX FILES");
            else std::snprintf(label, sizeof(label), "%s", mVoiceBankFiles[mVoiceBankIndex]);
        } else
            std::snprintf(label, sizeof(label), "%u", value);
        std::memcpy(line2, label, std::min<std::size_t>(std::strlen(label), columns));
    } else if (mVolumeEditMode) {
        std::snprintf(label, sizeof(label), "Master Volume");
        std::memcpy(line1, label, std::min<std::size_t>(std::strlen(label), columns));
        std::snprintf(label, sizeof(label), "%3u/128",
                      static_cast<unsigned>(mConfig.masterVolume));
        std::memcpy(line2, label, std::min<std::size_t>(std::strlen(label), columns));
    } else {
        if (columns < 13u) {
            std::snprintf(label, sizeof(label), "P%02u/%02u",
                          static_cast<unsigned>(mSynth.currentProgram() + 1u), 64u);
        } else {
            std::snprintf(label, sizeof(label), "Program %02u/%02u",
                          static_cast<unsigned>(mSynth.currentProgram() + 1u), 64u);
        }
        std::memcpy(line1, label, std::min<std::size_t>(std::strlen(label), columns));
        char toneName[17];
        if (mSynth.currentToneName(toneName, sizeof(toneName)) && toneName[0] != '\0')
            std::memcpy(line2, toneName, std::min<std::size_t>(std::strlen(toneName), columns));
        else
            std::memcpy(line2, "No tone loaded", 14u);
    }

    const char clear[] = "\x1B[H\x1B[J";
    mLCD->Write(clear, sizeof(clear) - 1u);
    mLCD->Write(line1, columns);
    mLCD->Write("\n", 1u);
    mLCD->Write(line2, columns);
}

void CKernel::stepProgram(int direction) noexcept {
    if (direction == 0) return;
    const int current = static_cast<int>(mSynth.currentProgram());
    for (int step = 1; step <= 64; ++step) {
        int candidate = (current + (direction > 0 ? step : -step)) % 64;
        if (candidate < 0) candidate += 64;
        if (mSynth.hasProgram(static_cast<std::uint8_t>(candidate)) &&
            mSynth.selectProgram(static_cast<std::uint8_t>(candidate))) {
            if (mConfig.toneBankEnabled && !saveToneBank())
                mLogger.Write(GetKernelName(), LogWarning,
                              "Could not persist selected program");
            updateDisplay();
            return;
        }
    }
}

void CKernel::adjustMasterVolume(int direction) noexcept {
    if (direction == 0) return;
    const int next = static_cast<int>(mConfig.masterVolume) + direction;
    const int bounded = next < 0 ? 0 : next > 128 ? 128 : next;
    if (bounded == static_cast<int>(mConfig.masterVolume)) return;
    mConfig.masterVolume = static_cast<std::uint8_t>(bounded);
    mSynth.setMasterVolume(mConfig.masterVolume);
    updateDisplay();
}

void CKernel::commitPerformanceEdit() noexcept {
    if (!mHasCurrentOperation || !mCurrentOperation.valid()) return;
    const std::uint8_t slot = static_cast<std::uint8_t>(mConfig.operationMemorySlot - 1u);
    if (!applyOperationMemory(mCurrentOperation)) {
        mLogger.Write(GetKernelName(), LogWarning, "Performance edit rejected: referenced tone is unavailable");
        return;
    }
    if (!mOperationBank.set(slot, mCurrentOperation)) return;
    mOperationBank.setSelectedSlot(slot);
    if (mConfig.operationMemoryEnabled && !saveOperationMemory())
        mLogger.Write(GetKernelName(), LogWarning, "Could not save edited operation memory");
}

void CKernel::adjustPerformanceParameter(int direction) noexcept {
    if (direction == 0) return;
    if (mEditorPage == 62u) {
        if (mVoiceBankCount != 0u) {
            const int count = static_cast<int>(mVoiceBankCount);
            int next = (static_cast<int>(mVoiceBankIndex) + direction) % count;
            if (next < 0) next += count;
            mVoiceBankIndex = static_cast<unsigned>(next);
        }
        updateDisplay();
        return;
    }
    if (mEditorPage == 0u) { adjustMasterVolume(direction); return; }
    if (mEditorPage == 1u) {
        const int slot = static_cast<int>(mConfig.operationMemorySlot) + direction;
        mConfig.operationMemorySlot = static_cast<std::uint8_t>(slot < 1 ? 64 : slot > 64 ? 1 : slot);
        const std::uint8_t index = static_cast<std::uint8_t>(mConfig.operationMemorySlot - 1u);
        minicz::CZ1OperationMemory selected{};
        if (mOperationBank.get(index, selected)) {
            if (applyOperationMemory(selected)) {
                mCurrentOperation = selected;
                mHasCurrentOperation = true;
            } else mHasCurrentOperation = false;
        } else if (captureOperationMemory(selected)) {
            mCurrentOperation = selected;
            mHasCurrentOperation = true;
        } else mHasCurrentOperation = false;
        mOperationBank.setSelectedSlot(index);
        if (mConfig.operationMemoryEnabled && !saveOperationMemory())
            mLogger.Write(GetKernelName(), LogWarning, "Could not save selected operation-memory slot");
        updateDisplay();
        return;
    }
    if (!mHasCurrentOperation && mEditorPage < 24u) return;
    auto& op = mCurrentOperation.raw;
    const auto bounded = [direction](unsigned value, unsigned maximum) noexcept {
        const int next = static_cast<int>(value) + direction;
        return static_cast<unsigned>(next < 0 ? 0 : next > static_cast<int>(maximum) ? maximum : next);
    };
    const auto wrapped = [direction](unsigned value, unsigned maximum) noexcept {
        const int modulus = static_cast<int>(maximum + 1u);
        int next = (static_cast<int>(value) + direction) % modulus;
        if (next < 0) next += modulus;
        return static_cast<unsigned>(next);
    };
    switch (mEditorPage) {
    case 2u: op[6] = static_cast<std::uint8_t>(bounded(op[6], 12u)); break;
    case 3u: op[7] = static_cast<std::uint8_t>(bounded(op[7], 99u)); break;
    case 4u: op[8] = static_cast<std::uint8_t>(bounded(op[8], 15u)); break;
    case 5u: op[1] = static_cast<std::uint8_t>(bounded(op[1], 99u)); break;
    case 6u: op[2] = static_cast<std::uint8_t>(op[2] ? 0u : 1u); break;
    case 7u: op[3] = static_cast<std::uint8_t>(bounded(op[3], 99u)); break;
    case 8u: {
        int note = static_cast<int>(op[4] & 0x3Fu);
        if (op[4] & 0x40u) note = -note;
        note += direction; if (note < -12) note = -12; if (note > 12) note = 12;
        op[4] = static_cast<std::uint8_t>((note < 0 ? 0x40u : 0u) | (note < 0 ? -note : note));
        break;
    }
    case 9u: op[5] = static_cast<std::uint8_t>(op[5] ? 0u : 1u); break;
    case 10u: case 11u: {
        const std::uint8_t bit = mCurrentOperation.mode() == 0u ? (mEditorPage == 10u ? 0x08u : 0x10u) : (mEditorPage == 10u ? 0x10u : 0x20u);
        const bool enabling = (op[9] & bit) == 0u;
        op[9] ^= bit;
        if (enabling) {
            const std::uint8_t other = mEditorPage == 10u
                ? (mCurrentOperation.mode() == 0u ? 0x10u : 0x20u)
                : (mCurrentOperation.mode() == 0u ? 0x08u : 0x10u);
            op[9] &= static_cast<std::uint8_t>(~other);
        }
        break;
    }
    case 12u: {
        const bool enable = !mPerformance.chorusEnabled;
        if (mCurrentOperation.mode() == 0u) {
            if (enable) op[9] &= static_cast<std::uint8_t>(~0x01u);
            else op[9] |= 0x01u;
        } else if (mCurrentOperation.mode() == 1u) {
            op[9] = static_cast<std::uint8_t>((op[9] & ~0x03u) | (enable ? 0x03u : 0u));
        } else {
            if (enable) { op[9] |= 0x01u; op[11] |= 0x01u; }
            else { op[9] &= static_cast<std::uint8_t>(~0x01u); op[11] &= static_cast<std::uint8_t>(~0x01u); }
        }
        break;
    }
    case 13u: {
        const std::uint8_t previousMode = mCurrentOperation.mode();
        const std::uint8_t nextMode = static_cast<std::uint8_t>(wrapped(previousMode, 2u));
        const bool lowerPortamento = (op[9] & (previousMode == 0u ? 0x08u : 0x10u)) != 0u;
        const bool lowerGlide = (op[9] & (previousMode == 0u ? 0x10u : 0x20u)) != 0u;
        const bool upperPortamento = previousMode == 2u
            ? (op[11] & 0x10u) != 0u : lowerPortamento;
        const bool upperGlide = previousMode == 2u
            ? (op[11] & 0x20u) != 0u : lowerGlide;
        mPerformance.performanceMode = nextMode;
        if (nextMode != 0u &&
            (mPerformance.performanceTone2 < 1u || mPerformance.performanceTone2 > 64u ||
             !mSynth.hasProgram(static_cast<std::uint8_t>(mPerformance.performanceTone2 - 1u)))) {
            for (std::uint8_t candidate = 0u; candidate < 64u; ++candidate) {
                if (candidate != mSynth.currentProgram() && mSynth.hasProgram(candidate)) {
                    mPerformance.performanceTone2 = static_cast<std::uint8_t>(candidate + 1u);
                    break;
                }
            }
        }
        minicz::CZ1OperationMemory converted{};
        if (!captureOperationMemory(converted)) {
            mPerformance.performanceMode = previousMode;
            return;
        }
        for (unsigned i = 1u; i <= 8u; ++i) converted.raw[i] = op[i];
        if (nextMode == 0u) {
            if (lowerPortamento) converted.raw[9] |= 0x08u;
            if (lowerGlide) converted.raw[9] |= 0x10u;
        } else {
            if (lowerPortamento) converted.raw[9] |= 0x10u;
            if (lowerGlide) converted.raw[9] |= 0x20u;
            if (nextMode == 2u) {
                if (upperPortamento) converted.raw[11] |= 0x10u;
                if (upperGlide) converted.raw[11] |= 0x20u;
            }
        }
        if (!converted.valid() || !applyOperationMemory(converted)) {
            mPerformance.performanceMode = previousMode;
            return;
        }
        mCurrentOperation = converted;
        commitPerformanceEdit();
        updateDisplay();
        return;
    }
    case 14u: {
        const int current = static_cast<int>(mPerformance.performanceTone2);
        for (int step = 1; step <= 64; ++step) {
            int candidate = (current - 1 + (direction > 0 ? step : -step) + 64) % 64;
            if (candidate != static_cast<int>(mSynth.currentProgram()) &&
                mSynth.hasProgram(static_cast<std::uint8_t>(candidate))) {
                mPerformance.performanceTone2 = static_cast<std::uint8_t>(candidate + 1);
                if (mCurrentOperation.mode() == 1u) op[12] = static_cast<std::uint8_t>(64u + candidate);
                else if (mCurrentOperation.mode() == 2u) op[15] = static_cast<std::uint8_t>(64u + candidate);
                break;
            }
        }
        break;
    }
    case 15u:
        if (mCurrentOperation.mode() == 1u) op[13] = static_cast<std::uint8_t>(std::max(1u, bounded(op[13], 15u)));
        else if (mCurrentOperation.mode() == 2u) op[16] = static_cast<std::uint8_t>(std::max(1u, bounded(op[16], 15u)));
        else return;
        break;
    case 16u:
        if (mCurrentOperation.mode() == 1u) op[14] = static_cast<std::uint8_t>(std::max(1u, bounded(op[14], 15u)));
        else if (mCurrentOperation.mode() == 2u) op[17] = static_cast<std::uint8_t>(std::max(1u, bounded(op[17], 15u)));
        else return;
        break;
    case 17u:
        if (mCurrentOperation.mode() != 2u) return;
        op[13] = static_cast<std::uint8_t>(std::max(1u, std::min(60u, bounded(op[13], 60u))));
        break;
    case 18u: {
        if (mCurrentOperation.mode() != 1u) return;
        unsigned fine = (op[15] >> 4u) * 15u + (op[15] & 0x0Fu) - 1u;
        fine = direction > 0 ? std::min(60u, fine + 1u) : (fine == 0u ? 0u : fine - 1u);
        const unsigned encodedFine = fine + 1u;
        op[15] = static_cast<std::uint8_t>(((encodedFine / 15u) << 4u) | (encodedFine % 15u));
        break;
    }
    case 19u: {
        if (mCurrentOperation.mode() != 1u) return;
        int coarse = static_cast<int>(op[16] & 0x3Fu);
        if (op[16] & 0x40u) coarse = -coarse;
        coarse += direction;
        if (coarse < -47) coarse = -47;
        if (coarse > 47) coarse = 47;
        op[16] = static_cast<std::uint8_t>((coarse < 0 ? 0x40u : 0u) | (coarse < 0 ? -coarse : coarse));
        break;
    }
    case 20u: case 21u: {
        if (mCurrentOperation.mode() != 2u) return;
        std::uint8_t& shift = op[mEditorPage == 20u ? 18u : 19u];
        int value = shift == 0x81u ? 1 : shift == 0x82u ? 2 : 0;
        value = (value + direction + 3) % 3;
        shift = value == 1 ? 0x81u : value == 2 ? 0x82u : 0u;
        break;
    }
    case 22u: case 23u: {
        if (mCurrentOperation.mode() != 2u) return;
        const bool portamento = mEditorPage == 22u;
        const std::uint8_t bit = portamento ? 0x10u : 0x20u;
        const std::uint8_t other = portamento ? 0x20u : 0x10u;
        std::uint8_t& flags = op[11u];
        const bool enabling = (flags & bit) == 0u;
        flags ^= bit;
        if (enabling) flags &= static_cast<std::uint8_t>(~other);
        break;
    }
    case 24u: {
        mToneEditSecondary = !mToneEditSecondary;
        updateDisplay();
        return;
    }
    case 25u: case 26u: case 27u: case 28u: case 29u:
    case 30u: case 31u: case 32u: case 33u:
    case 34u: case 35u: case 36u: case 37u: case 38u: case 39u:
    case 40u: case 41u: case 42u: case 43u: case 44u: case 45u: case 46u:
    case 47u: case 48u: case 49u: case 50u: case 51u: case 52u:
    case 53u: case 54u: case 55u: case 56u: case 57u: case 58u:
    case 59u: case 60u: {
        minicz::CZ1Tone edited{};
        const std::uint8_t program = mToneEditSecondary
            ? static_cast<std::uint8_t>(mPerformance.performanceTone2 - 1u)
            : mSynth.currentProgram();
        if (mToneEditSecondary) {
            if (mPerformance.performanceTone2 < 1u ||
                mPerformance.performanceTone2 > 64u ||
                !mSynth.copyProgramTone(program, edited)) {
                mLogger.Write(GetKernelName(), LogWarning,
                              "Tone editor: secondary program is not loaded");
                return;
            }
        } else if (!mSynth.copyProgramTone(program, edited)) {
            mLogger.Write(GetKernelName(), LogWarning,
                          "Tone editor: current program is not loaded");
            return;
        }
        auto& raw = edited.raw;
        auto read16 = [&raw](unsigned low) noexcept -> unsigned {
            return static_cast<unsigned>(raw[low]) |
                   (static_cast<unsigned>(raw[low + 1u]) << 8u);
        };
        auto write16 = [&raw](unsigned low, unsigned value) noexcept {
            raw[low] = static_cast<std::uint8_t>(value & 0xFFu);
            raw[low + 1u] = static_cast<std::uint8_t>((value >> 8u) & 0xFFu);
        };
        switch (mEditorPage) {
        case 25u: raw[0] = static_cast<std::uint8_t>((raw[0] & 0xFCu) | wrapped(raw[0] & 0x03u, 3u)); break;
        case 26u: {
            unsigned octave = (raw[0] >> 2u) & 3u;
            octave = wrapped(octave, 2u);
            raw[0] = static_cast<std::uint8_t>((raw[0] & 0x03u) | (octave << 2u));
            break;
        }
        case 27u: raw[1] = raw[1] ? 0u : 1u; break;
        case 28u: raw[3] = static_cast<std::uint8_t>(bounded(raw[3], 47u)); break;
        case 29u: raw[2] = static_cast<std::uint8_t>(bounded(raw[2] >> 2u, 63u) << 2u); break;
        case 30u: {
            constexpr std::uint8_t mask = 0x2Cu;
            unsigned wave = (raw[4] & 0x20u) ? 3u : (raw[4] & 0x08u) ? 2u :
                            (raw[4] & 0x04u) ? 1u : 0u;
            wave = wrapped(wave, 3u);
            raw[4] &= static_cast<std::uint8_t>(~mask);
            raw[4] |= wave == 3u ? 0x20u : wave == 2u ? 0x08u : wave == 1u ? 0x04u : 0u;
            break;
        }
        case 31u: case 32u: case 33u: {
            const unsigned displayOffset = mEditorPage == 31u ? 5u :
                                           mEditorPage == 32u ? 8u : 11u;
            const unsigned machineOffset = displayOffset + 1u;
            const auto parameter = static_cast<minicz::CZ1VibratoParameter>(mEditorPage - 31u);
            unsigned human = raw[displayOffset];
            human = direction > 0 ? (human < 99u ? human + 1u : 99u)
                                  : (human > 0u ? human - 1u : 0u);
            std::uint16_t machine = 0u;
            if (!minicz::CZ1VibratoValueCodec::humanToMachine(
                    parameter, static_cast<std::uint8_t>(human), machine))
                return;
            raw[displayOffset] = static_cast<std::uint8_t>(human);
            write16(machineOffset, machine);
            break;
        }
        case 34u:
            mToneEditEnvelope = static_cast<std::uint8_t>(wrapped(mToneEditEnvelope, 5u));
            updateDisplay();
            return;
        case 35u:
            mToneEditStage = static_cast<std::uint8_t>(wrapped(mToneEditStage, 7u));
            updateDisplay();
            return;
        case 36u: case 37u: case 38u: case 39u: {
            static constexpr std::uint8_t base[2][3] = {{55u,38u,21u},{112u,95u,78u}};
            static constexpr std::uint8_t end[2][3] = {{54u,37u,20u},{111u,94u,77u}};
            const unsigned line = mToneEditEnvelope / 3u;
            const unsigned domain = mToneEditEnvelope % 3u;
            const unsigned offset = base[line][domain] + 2u * mToneEditStage;
            if (mEditorPage == 36u || mEditorPage == 37u) {
                const auto domain = static_cast<minicz::CZ1EnvelopeDomain>(mToneEditEnvelope % 3u);
                const bool rate = mEditorPage == 36u;
                std::uint8_t& stored = raw[offset + (rate ? 0u : 1u)];
                std::uint16_t human = 0u;
                const bool decoded = rate
                    ? minicz::CZ1EnvelopeValueCodec::machineToHumanRate(domain, stored & 0x7Fu, human)
                    : minicz::CZ1EnvelopeValueCodec::machineToHumanLevel(domain, stored & 0x7Fu, human);
                if (!decoded) human = 0u;
                const std::uint16_t maximum = rate
                    ? minicz::CZ1EnvelopeValueCodec::maximumHumanRate(domain)
                    : minicz::CZ1EnvelopeValueCodec::maximumHumanLevel(domain);
                const auto nextHuman = static_cast<std::uint16_t>(bounded(human, maximum));
                std::uint8_t machine = 0u;
                const bool encoded = rate
                    ? minicz::CZ1EnvelopeValueCodec::humanToMachineRate(domain, nextHuman, machine)
                    : minicz::CZ1EnvelopeValueCodec::humanToMachineLevel(domain, nextHuman, machine);
                if (!encoded) return;
                stored = static_cast<std::uint8_t>((stored & 0x80u) | machine);
            } else if (mEditorPage == 38u) {
                const unsigned endOffset = end[line][domain];
                const unsigned value = bounded(raw[endOffset] & 0x07u, 7u);
                raw[endOffset] = static_cast<std::uint8_t>((raw[endOffset] & 0xF8u) | value);
            } else {
                raw[offset + 1u] ^= 0x80u;
            }
            break;
        }
        case 40u: case 41u: case 42u: case 43u: case 44u: case 45u: case 46u:
        case 47u: case 48u: case 49u: {
            unsigned word = (static_cast<unsigned>(raw[14]) << 8u) | raw[15];
            if (mEditorPage == 40u)
                word = (word & ~(7u << 13u)) | (wrapped((word >> 13u) & 7u, 7u) << 13u);
            else if (mEditorPage == 41u)
                word = (word & ~(7u << 10u)) | (wrapped((word >> 10u) & 7u, 7u) << 10u);
            else if (mEditorPage == 42u)
                word ^= 0x0200u;
            else if (mEditorPage == 43u)
                word = (word & ~(7u << 6u)) | (wrapped((word >> 6u) & 7u, 7u) << 6u);
            else if (mEditorPage == 44u)
                word = (word & ~(7u << 3u)) | (wrapped((word >> 3u) & 7u, 7u) << 3u);
            else if (mEditorPage == 45u)
                word ^= 0x0004u;
            else {
                unsigned secondWord = (static_cast<unsigned>(raw[71]) << 8u) | raw[72];
                if (mEditorPage == 46u)
                    secondWord = (secondWord & ~(7u << 13u)) | (wrapped((secondWord >> 13u) & 7u, 7u) << 13u);
                else if (mEditorPage == 47u)
                    secondWord = (secondWord & ~(7u << 10u)) | (wrapped((secondWord >> 10u) & 7u, 7u) << 10u);
                else if (mEditorPage == 48u)
                    secondWord ^= 0x0200u;
                else
                    secondWord = (secondWord & ~(7u << 6u)) | (wrapped((secondWord >> 6u) & 7u, 7u) << 6u);
                raw[71] = static_cast<std::uint8_t>((secondWord >> 8u) & 0xFFu);
                raw[72] = static_cast<std::uint8_t>(secondWord & 0xFFu);
            }
            raw[14] = static_cast<std::uint8_t>((word >> 8u) & 0xFFu);
            raw[15] = static_cast<std::uint8_t>(word & 0xFFu);
            break;
        }
        case 50u:
            mToneNameIndex = static_cast<std::uint8_t>(wrapped(mToneNameIndex, 15u));
            updateDisplay();
            return;
        case 51u: {
            int character = static_cast<int>(raw[128u + mToneNameIndex]);
            if (character < 32 || character > 126) character = 32;
            character += direction;
            if (character < 32) character = 126;
            if (character > 126) character = 32;
            raw[128u + mToneNameIndex] = static_cast<std::uint8_t>(character);
            break;
        }
        case 52u:
            mToneEditLine = static_cast<std::uint8_t>(mToneEditLine ? 0u : 1u);
            updateDisplay();
            return;
        case 53u: case 54u: case 55u: case 56u: case 57u: case 58u: {
            const unsigned offset = mToneEditLine ? 57u : 0u;
            if (mEditorPage == 53u) {
                const unsigned sensitivity = bounded(15u - (raw[54u + offset] >> 4u), 15u);
                raw[54u + offset] = static_cast<std::uint8_t>((raw[54u + offset] & 0x0Fu) |
                                                              ((15u - sensitivity) << 4u));
            } else if (mEditorPage == 54u) {
                const unsigned sensitivity = bounded(15u - (raw[37u + offset] >> 4u), 15u);
                raw[37u + offset] = static_cast<std::uint8_t>((raw[37u + offset] & 0x0Fu) |
                                                              ((15u - sensitivity) << 4u));
            } else if (mEditorPage == 55u) {
                raw[18u + offset] = static_cast<std::uint8_t>(bounded(raw[18u + offset], 9u));
            } else if (mEditorPage == 56u) {
                const unsigned attenuation = bounded(raw[16u + offset] >> 4u, 14u);
                raw[16u + offset] = static_cast<std::uint8_t>((attenuation << 4u) |
                                                              (raw[16u + offset] & 0x0Fu));
            } else if (mEditorPage == 57u) {
                const unsigned keyFollow = bounded(raw[16u + offset] & 0x0Fu, 9u);
                raw[16u + offset] = static_cast<std::uint8_t>((raw[16u + offset] & 0xF0u) |
                                                              keyFollow);
            } else {
                const unsigned sensitivity = bounded(15u - (raw[20u + offset] >> 4u), 15u);
                raw[20u + offset] = static_cast<std::uint8_t>((raw[20u + offset] & 0x0Fu) |
                                                              ((15u - sensitivity) << 4u));
            }
            break;
        }
        case 59u:
            if (!minicz::copyCZ1ToneLine(edited, 0u, 1u)) return;
            break;
        case 60u:
            if (!minicz::copyCZ1ToneLine(edited, 1u, 0u)) return;
            break;
        default: return;
        }
        if (!edited.validNative()) {
            mLogger.Write(GetKernelName(), LogWarning, "Tone edit rejected by native CZ range validation");
            return;
        }
        if (!mSynth.storeProgramTone(program, edited)) {
            mLogger.Write(GetKernelName(), LogWarning, "Could not update tone program bank");
            return;
        }
        if (mToneEditSecondary && !mSynth.setSecondaryTone(edited)) {
            mLogger.Write(GetKernelName(), LogWarning, "Could not update secondary tone engine");
            return;
        }
        if (mConfig.toneBankEnabled && !saveToneBank())
            mLogger.Write(GetKernelName(), LogWarning, "Could not persist edited tone bank");
        updateDisplay();
        return;
    }
    default: return;
    }
    if (!mCurrentOperation.valid()) return;
    commitPerformanceEdit();
    updateDisplay();
}
void CKernel::pollControls() noexcept {
    if (mLCD == nullptr) return;
    static const int8_t transitions[16] = {
         0, -1,  1,  0,
         1,  0,  0, -1,
        -1,  0,  0,  1,
         0,  1, -1,  0
    };
    const int state = static_cast<int>((mEncoderA.Read() << 1u) |
                                       mEncoderB.Read());
    const unsigned index = static_cast<unsigned>((mEncoderState << 2) | state);
    mEncoderAccumulator += transitions[index];
    mEncoderState = state;
    if (mEncoderAccumulator >= 4) {
        if (mPerformanceEditMode) adjustPerformanceParameter(1);
        else if (mVolumeEditMode) adjustMasterVolume(1);
        else stepProgram(1);
        mEncoderAccumulator = 0;
    } else if (mEncoderAccumulator <= -4) {
        if (mPerformanceEditMode) adjustPerformanceParameter(-1);
        else if (mVolumeEditMode) adjustMasterVolume(-1);
        else stepProgram(-1);
        mEncoderAccumulator = 0;
    }

    const bool pressed = mEncoderButton.Read() == LOW;
    const u64 now = CTimer::GetClockTicks64();
    if (pressed && !mButtonWasPressed) {
        mButtonDownTick = now;
        mLongPressHandled = false;
    }
    if (pressed && !mLongPressHandled &&
        now - mButtonDownTick >= 750000u) {
        if (mPerformanceEditMode) mPerformanceEditMode = false;
        else { mPerformanceEditMode = true; mEditorPage = 0u; }
        mLongPressHandled = true;
        updateDisplay();
    }
    if (!pressed && mButtonWasPressed && !mLongPressHandled &&
        now - mLastButtonTick >= 200000u) {
        if (mPerformanceEditMode) {
            if (mEditorPage == 61u) {
                sendCurrentToneDump();
            } else if (mEditorPage == 62u) {
                loadSelectedVoiceBank();
            } else {
                mEditorPage = static_cast<std::uint8_t>((mEditorPage + 1u) % 63u);
                updateDisplay();
            }
        } else if (mVolumeEditMode) {
            mVolumeEditMode = false;
            updateDisplay();
        } else {
            stepProgram(1);
        }
        mLastButtonTick = now;
    }
    mButtonWasPressed = pressed;
}

void CKernel::pollDINMidiInput() noexcept {
    if (!mConfig.midiInputEnabled || !mDINReady || mDINSerial == nullptr) return;
    u8 bytes[64];
    for (;;) {
        const int count = mDINSerial->Read(bytes, sizeof(bytes));
        if (count <= 0) return;
        for (int i = 0; i < count; ++i)
            mMidiParser.feedByte(bytes[i], midiEventHandler, this);
        if (count < static_cast<int>(sizeof(bytes))) return;
    }
}
