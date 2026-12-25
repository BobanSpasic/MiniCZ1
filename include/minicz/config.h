#pragma once

#include <cstddef>
#include <cstdint>

namespace minicz {

enum class AudioDevice : std::uint8_t { Pwm, I2S, HDMI };

struct RuntimeConfig {
    AudioDevice audioDevice = AudioDevice::Pwm;
    std::uint32_t sampleRate = 48000;
    std::uint16_t chunkSize = 256; // Interleaved stereo sample words, MiniDexed convention.
    std::uint32_t midiBaudRate = 31250;
    std::uint8_t dinUartDevice = 0;
    // 0 means omni; 1..16 select a single MIDI channel.
    std::uint8_t midiChannel = 0;
    std::uint8_t masterVolume = 64;
    bool channelsSwapped = false;
    std::uint8_t dacI2cAddress = 0;
    bool midiInputEnabled = true;
    bool sysexEnabled = true;
    bool toneBankEnabled = true;
};

// Parse MiniDexed-style key=value files. Unknown keys are ignored so a
// shared MiniDexed hardware configuration can contain unrelated UI options.
// Invalid recognized values leave the corresponding default unchanged.
bool parseRuntimeConfig(const char* data, std::size_t length,
                        RuntimeConfig& config) noexcept;

} // namespace minicz
