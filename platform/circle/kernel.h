#pragma once

#include <circle_stdlib_app.h>
#include <circle/sound/pwmsoundbasedevice.h>
#include "minicz/synth.h"

class CKernel : public CStdlibAppStdio {
public:
    CKernel();
    CStdlibApp::TShutdownMode Run();

private:
    static constexpr unsigned SampleRate = 48000;
    static constexpr unsigned FramesPerBlock = 128;
    static constexpr unsigned QueueFrames = 512;

    CPWMSoundBaseDevice mSound;
    minicz::Synth mSynth;
    int16_t mPcm[FramesPerBlock * 2];
};
