#include "minicz/audio_output.h"

#include <cmath>

namespace minicz {
namespace {

std::int16_t convertSample(float sample, AudioOutputStats* stats) noexcept {
    // Keep the final hardware conversion defensive: a single NaN/Inf must not
    // poison the PCM stream. Counters let the platform report faults without
    // adding logging or allocation to the realtime audio path.
    if (!std::isfinite(sample)) {
        if (stats) ++stats->nonFiniteSamples;
        return 0;
    }
    const float magnitude = std::fabs(sample);
    if (stats && magnitude > stats->peak) stats->peak = magnitude;
    if (sample > 1.0f) {
        if (stats) ++stats->clippedSamples;
        sample = 1.0f;
    } else if (sample < -1.0f) {
        if (stats) ++stats->clippedSamples;
        sample = -1.0f;
    }
    // Use a symmetric full-scale multiplier so +1.0 maps to +32767 and
    // -1.0 maps to -32767; this intentionally avoids the asymmetric -32768.
    return static_cast<std::int16_t>(sample * 32767.0f);
}

} // namespace

void convertStereoToPcm16(float left, float right, bool swapChannels,
                          std::int16_t* output,
                          AudioOutputStats* stats) noexcept {
    if (output == nullptr) return;
    const std::int16_t pcmLeft = convertSample(left, stats);
    const std::int16_t pcmRight = convertSample(right, stats);
    output[swapChannels ? 1 : 0] = pcmLeft;
    output[swapChannels ? 0 : 1] = pcmRight;
    if (stats) ++stats->frames;
}

} // namespace minicz
