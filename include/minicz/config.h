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
    bool chorusEnabled = false;
    std::uint8_t chorusRate = 34;
    std::uint8_t chorusDepth = 64;
    std::uint8_t chorusMix = 45;
    // 0=Normal, 1=Tone Mix, 2=Key Split. PerformanceTone2 is 1-based.
    std::uint8_t performanceMode = 0;
    std::uint8_t performanceTone2 = 2;
    std::uint8_t splitPoint = 24; // CZ-1 keyboard key number, 1..60.
    std::uint8_t tone1Level = 15;
    std::uint8_t tone2Level = 15;
    bool tone1Enabled = true;
    bool tone2Enabled = true;
    std::uint8_t afterTouchModDepth = 50;
    std::uint8_t afterTouchAmpRange = 0;
    std::uint8_t pitchBendRange = 3;
    bool portamentoEnabled = false;
    std::uint8_t portamentoTime = 30;
    bool portamentoSweep = false;
    bool glideEnabled = false;
    bool upperPortamentoEnabled = false;
    bool upperGlideEnabled = false;
    std::int8_t glideNote = -2;
    std::uint8_t glideTime = 30;
    bool lowerSustainEnabled = true;
    bool upperSustainEnabled = true;
    bool operationMemoryEnabled = true;
    std::uint8_t operationMemorySlot = 1;
    bool operationMemoryWrite = false;
    bool operationMemoryProgramChange = true;
    bool lcdEnabled = false;
    std::uint8_t i2cDevice = 1;
    std::uint8_t lcdI2cAddress = 0x27;
    std::uint8_t lcdColumns = 16;
    std::uint8_t lcdRows = 2;
    std::uint8_t encoderPinA = 22;
    std::uint8_t encoderPinB = 23;
    std::uint8_t encoderButtonPin = 24;
};

// Parse MiniDexed-style key=value files. Unknown keys are ignored so a
// shared MiniDexed hardware configuration can contain unrelated UI options.
// Invalid recognized values leave the corresponding default unchanged.
bool parseRuntimeConfig(const char* data, std::size_t length,
                        RuntimeConfig& config) noexcept;

} // namespace minicz
