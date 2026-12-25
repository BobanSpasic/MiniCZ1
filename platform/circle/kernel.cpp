#include "kernel.h"

#include <circle/timer.h>
#include <cmath>

CKernel::CKernel()
: CStdlibAppStdio("MiniCZ1"),
  mSound(&mInterrupt, SampleRate, FramesPerBlock * 2u),
  mDINSerial(0, FALSE, MINICZ1_DIN_UART_DEVICE),
  mMidiParser(),
  mReceivedTone(),
  mDINReady(false),
  mHasReceivedTone(false),
  mSynth(),
  mPcm{} {
    mSynth.setSampleRate(static_cast<float>(SampleRate));
}

CStdlibApp::TShutdownMode CKernel::Run() {
    mLogger.Write(GetKernelName(), LogNotice, "MiniCZ1 Circle Pi 4 firmware starting");
    mDINReady = mDINSerial.Initialize(31250, 8, 1, CSerialDevice::ParityNone);
    mLogger.Write(GetKernelName(), mDINReady ? LogNotice : LogWarning,
                  "DIN MIDI UART: %s", mDINReady ? "31250 baud active" : "unavailable");
    if (!mSound.AllocateQueueFrames(QueueFrames)) {
        mLogger.Write(GetKernelName(), LogPanic, "Cannot allocate PWM audio queue");
        return ShutdownHalt;
    }
    mSound.SetWriteFormat(SoundFormatSigned16, 2);

    while (mSound.GetQueueFramesAvail() + FramesPerBlock <= QueueFrames) {
        for (unsigned i = 0; i < FramesPerBlock; ++i) {
            const float sample = mSynth.process();
            const float bounded = std::isfinite(sample)
                ? (sample < -1.0f ? -1.0f : sample > 1.0f ? 1.0f : sample)
                : 0.0f;
            const int16_t pcm = static_cast<int16_t>(bounded * 32767.0f);
            mPcm[2u * i] = pcm;
            mPcm[2u * i + 1u] = pcm;
        }
        if (mSound.Write(mPcm, sizeof(mPcm)) != static_cast<int>(sizeof(mPcm)))
            break;
    }

    if (!mSound.Start()) {
        mLogger.Write(GetKernelName(), LogPanic, "Cannot start PWM audio");
        return ShutdownHalt;
    }
    mLogger.Write(GetKernelName(), LogNotice, "PWM stereo audio running at 48 kHz");
    while (mSound.IsActive()) {
        pollDINMidiInput();
        while (mSound.GetQueueFramesAvail() + FramesPerBlock <= QueueFrames) {
            for (unsigned i = 0; i < FramesPerBlock; ++i) {
                const float sample = mSynth.process();
                const float bounded = std::isfinite(sample)
                    ? (sample < -1.0f ? -1.0f : sample > 1.0f ? 1.0f : sample)
                    : 0.0f;
                const int16_t pcm = static_cast<int16_t>(bounded * 32767.0f);
                mPcm[2u * i] = pcm;
                mPcm[2u * i + 1u] = pcm;
            }
            if (mSound.Write(mPcm, sizeof(mPcm)) != static_cast<int>(sizeof(mPcm)))
                break;
        }
    }
    mSound.Cancel();
    return ShutdownHalt;
}

void CKernel::midiEventHandler(void* context, const minicz::MidiEvent& event) noexcept {
    CKernel* self = static_cast<CKernel*>(context);
    if (self == 0) return;
    if (event.type == minicz::MidiEventType::ChannelVoice) {
        const std::uint8_t kind = event.status & 0xF0u;
        if (kind == 0x90u) {
            if (event.data2 == 0u) self->mSynth.noteOff(event.data1);
            else self->mSynth.noteOn(event.data1, event.data2);
        } else if (kind == 0x80u) {
            self->mSynth.noteOff(event.data1);
        } else if (kind == 0xE0u) {
            const std::uint16_t value = static_cast<std::uint16_t>(event.data1) |
                (static_cast<std::uint16_t>(event.data2) << 7u);
            const float bend = (static_cast<float>(value) - 8192.0f) *
                (2.0f / 8192.0f);
            self->mSynth.setPitchBend(bend);
        } else if (kind == 0xB0u && event.data1 == 1u) {
            self->mSynth.setModulationWheel(event.data2);
        } else if (kind == 0xB0u && event.data1 == 7u) {
            self->mSynth.setMidiVolume(event.data2);
        } else if (kind == 0xB0u && event.data1 == 11u) {
            self->mSynth.setMidiExpression(event.data2);
        } else if (kind == 0xB0u && event.data1 == 121u) {
            self->mSynth.setPitchBend(0.0f);
            self->mSynth.setModulationWheel(0u);
            self->mSynth.setMidiVolume(127u);
            self->mSynth.setMidiExpression(127u);
        } else if (kind == 0xB0u && event.data1 == 123u) {
            self->mSynth.allNotesOff();
        } else if (kind == 0xB0u && event.data1 == 120u) {
            self->mSynth.panic();
        }
    } else if (event.type == minicz::MidiEventType::SysEx) {
        const minicz::CZ1SysExResult parsed =
            minicz::CZ1SysEx::parseToneDump(event.sysex, event.sysexLength);
        if (parsed.valid()) {
            self->mReceivedTone = parsed.tone;
            self->mHasReceivedTone = true;
            self->mSynth.setTone(parsed.tone);
            self->mLogger.Write(self->GetKernelName(), LogNotice,
                                "Received and loaded CZ tone (%s, MIDI channel %u)",
                                parsed.format == minicz::CZ1SysExFormat::Native144
                                    ? "144-byte native" : "128-byte legacy",
                                parsed.channel + 1u);
        } else {
            self->mLogger.Write(self->GetKernelName(), LogWarning,
                                "Rejected unsupported/invalid CZ SysEx tone frame");
        }
    }
}

void CKernel::pollDINMidiInput() noexcept {
    if (!mDINReady) return;
    u8 bytes[64];
    for (;;) {
        const int count = mDINSerial.Read(bytes, sizeof(bytes));
        if (count <= 0) return;
        for (int i = 0; i < count; ++i)
            mMidiParser.feedByte(bytes[i], midiEventHandler, this);
        if (count < static_cast<int>(sizeof(bytes))) return;
    }
}
