#include "kernel.h"

#include <circle/timer.h>
#include <cmath>

CKernel::CKernel()
: CStdlibAppStdio("MiniCZ1"),
  mSound(&mInterrupt, SampleRate, FramesPerBlock * 2u),
  mSynth(),
  mPcm{} {
    mSynth.setSampleRate(static_cast<float>(SampleRate));
}

CStdlibApp::TShutdownMode CKernel::Run() {
    mLogger.Write(GetKernelName(), LogNotice, "MiniCZ1 Circle Pi 4 firmware starting");
    if (!mSound.AllocateQueueFrames(QueueFrames)) {
        mLogger.Write(GetKernelName(), LogPanic, "Cannot allocate PWM audio queue");
        return ShutdownHalt;
    }
    mSound.SetWriteFormat(SoundFormatSigned16, 2);

    // Keep the first bare-metal milestone deterministic: render in the main
    // loop, never in the DMA interrupt. MIDI/UI drivers are added separately.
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
