#pragma once

#include <cstdint>

namespace minicz {

// Diagnostics are accumulated per rendered stereo frame. They describe the
// floating-point signal presented to the hardware PCM converter, not the DAC.
struct AudioOutputStats {
    std::uint64_t frames = 0;
    std::uint64_t clippedSamples = 0;
    std::uint64_t nonFiniteSamples = 0;
    float peak = 0.0f;
};

// Convert one stereo frame to signed PCM16. Output is always interleaved L,R;
// swapChannels changes which source is written to each physical channel.
void convertStereoToPcm16(float left, float right, bool swapChannels,
                          std::int16_t* output,
                          AudioOutputStats* stats = nullptr) noexcept;

} // namespace minicz
