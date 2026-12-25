#include "minicz/audio_output.h"

#include <cassert>
#include <cmath>
#include <cstdint>
#include <limits>

int main() {
    std::int16_t pcm[2]{};
    minicz::AudioOutputStats stats{};

    minicz::convertStereoToPcm16(0.5f, -0.5f, false, pcm, &stats);
    assert(pcm[0] == 16383);
    assert(pcm[1] == -16383);
    assert(stats.frames == 1 && stats.clippedSamples == 0 &&
           stats.nonFiniteSamples == 0);
    assert(std::fabs(stats.peak - 0.5f) < 0.00001f);

    minicz::convertStereoToPcm16(2.0f, -2.0f, true, pcm, &stats);
    assert(pcm[0] == -32767 && pcm[1] == 32767);
    assert(stats.frames == 2 && stats.clippedSamples == 2);

    minicz::convertStereoToPcm16(std::numeric_limits<float>::quiet_NaN(),
                                 std::numeric_limits<float>::infinity(),
                                 false, pcm, &stats);
    assert(pcm[0] == 0 && pcm[1] == 0);
    assert(stats.frames == 3 && stats.nonFiniteSamples == 2);

    minicz::convertStereoToPcm16(-1.0f, 1.0f, false, pcm);
    assert(pcm[0] == -32767 && pcm[1] == 32767);
    minicz::convertStereoToPcm16(0.0f, 0.0f, false, nullptr, &stats);
    assert(stats.frames == 3);
    return 0;
}
