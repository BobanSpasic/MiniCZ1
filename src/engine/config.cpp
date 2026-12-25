#include "minicz/config.h"

#include <cstdlib>
#include <cstring>

namespace minicz {
namespace {

bool equalIgnoreCase(const char* a, const char* b) noexcept {
    while (*a && *b) {
        char ca = *a++;
        char cb = *b++;
        if (ca >= 'A' && ca <= 'Z') ca = static_cast<char>(ca - 'A' + 'a');
        if (cb >= 'A' && cb <= 'Z') cb = static_cast<char>(cb - 'A' + 'a');
        if (ca != cb) return false;
    }
    return *a == *b;
}

char* trim(char* value) noexcept {
    while (*value == ' ' || *value == '\t' || *value == '\r') ++value;
    std::size_t n = std::strlen(value);
    while (n && (value[n - 1] == ' ' || value[n - 1] == '\t' ||
                 value[n - 1] == '\r')) value[--n] = '\0';
    return value;
}

bool number(const char* value, long min, long max, long& out) noexcept {
    if (!*value) return false;
    char* end = nullptr;
    const int base = value[0] == '0' && (value[1] == 'x' || value[1] == 'X') ? 0 : 10;
    const long parsed = std::strtol(value, &end, base);
    if (end == value || *trim(end) != '\0' || parsed < min || parsed > max)
        return false;
    out = parsed;
    return true;
}

bool booleanValue(const char* value, bool& out) noexcept {
    if (equalIgnoreCase(value, "1") || equalIgnoreCase(value, "true") ||
        equalIgnoreCase(value, "yes") || equalIgnoreCase(value, "on")) {
        out = true;
        return true;
    }
    if (equalIgnoreCase(value, "0") || equalIgnoreCase(value, "false") ||
        equalIgnoreCase(value, "no") || equalIgnoreCase(value, "off")) {
        out = false;
        return true;
    }
    return false;
}

} // namespace

bool parseRuntimeConfig(const char* data, std::size_t length,
                        RuntimeConfig& config) noexcept {
    if (data == nullptr) return false;
    bool allRecognizedValuesValid = true;
    std::size_t offset = 0;
    char line[192];

    while (offset < length) {
        std::size_t count = 0;
        bool overflow = false;
        while (offset < length && data[offset] != '\n') {
            if (count + 1 < sizeof(line)) line[count++] = data[offset];
            else overflow = true;
            ++offset;
        }
        if (offset < length && data[offset] == '\n') ++offset;
        if (overflow) {
            allRecognizedValuesValid = false;
            continue;
        }
        line[count] = '\0';

        char* text = trim(line);
        if (*text == '\0' || *text == '#' || *text == ';' || *text == '[')
            continue;
        char* separator = std::strchr(text, '=');
        if (separator == nullptr) continue;
        *separator++ = '\0';
        char* key = trim(text);
        char* value = trim(separator);
        char* comment = std::strpbrk(value, "#;");
        if (comment != nullptr) {
            *comment = '\0';
            value = trim(value);
        }

        long parsed = 0;
        bool valid = true;
        bool recognized = true;
        if (equalIgnoreCase(key, "SoundDevice")) {
            if (equalIgnoreCase(value, "pwm")) config.audioDevice = AudioDevice::Pwm;
            else if (equalIgnoreCase(value, "i2s")) config.audioDevice = AudioDevice::I2S;
            else if (equalIgnoreCase(value, "hdmi")) config.audioDevice = AudioDevice::HDMI;
            else valid = false;
        } else if (equalIgnoreCase(key, "SampleRate")) {
            valid = number(value, 8000, 96000, parsed) &&
                    (parsed == 44100 || parsed == 48000);
            if (valid) config.sampleRate = static_cast<std::uint32_t>(parsed);
        } else if (equalIgnoreCase(key, "ChunkSize")) {
            valid = number(value, 64, 4096, parsed) && (parsed % 2 == 0);
            if (valid) config.chunkSize = static_cast<std::uint16_t>(parsed);
        } else if (equalIgnoreCase(key, "MIDIBaudRate")) {
            valid = number(value, 31250, 31250, parsed);
            if (valid) config.midiBaudRate = static_cast<std::uint32_t>(parsed);
        } else if (equalIgnoreCase(key, "DINUARTDevice")) {
            valid = number(value, 0, 1, parsed);
            if (valid) config.dinUartDevice = static_cast<std::uint8_t>(parsed);
        } else if (equalIgnoreCase(key, "MIDIChannel")) {
            valid = number(value, 0, 16, parsed);
            if (valid) config.midiChannel = static_cast<std::uint8_t>(parsed);
        } else if (equalIgnoreCase(key, "MasterVolume")) {
            valid = number(value, 0, 128, parsed);
            if (valid) config.masterVolume = static_cast<std::uint8_t>(parsed);
        } else if (equalIgnoreCase(key, "DACI2CAddress")) {
            valid = number(value, 0, 127, parsed);
            if (valid) config.dacI2cAddress = static_cast<std::uint8_t>(parsed);
        } else if (equalIgnoreCase(key, "ChannelsSwapped")) {
            valid = booleanValue(value, config.channelsSwapped);
        } else if (equalIgnoreCase(key, "MIDIInputEnabled")) {
            valid = booleanValue(value, config.midiInputEnabled);
        } else if (equalIgnoreCase(key, "SysExEnabled")) {
            valid = booleanValue(value, config.sysexEnabled);
        } else if (equalIgnoreCase(key, "ToneBankEnabled")) {
            valid = booleanValue(value, config.toneBankEnabled);
        } else if (equalIgnoreCase(key, "ChorusEnabled")) {
            valid = booleanValue(value, config.chorusEnabled);
        } else if (equalIgnoreCase(key, "ChorusRate")) {
            valid = number(value, 0, 127, parsed);
            if (valid) config.chorusRate = static_cast<std::uint8_t>(parsed);
        } else if (equalIgnoreCase(key, "ChorusDepth")) {
            valid = number(value, 0, 127, parsed);
            if (valid) config.chorusDepth = static_cast<std::uint8_t>(parsed);
        } else if (equalIgnoreCase(key, "ChorusMix")) {
            valid = number(value, 0, 127, parsed);
            if (valid) config.chorusMix = static_cast<std::uint8_t>(parsed);
        } else if (equalIgnoreCase(key, "PerformanceMode")) {
            if (equalIgnoreCase(value, "normal")) config.performanceMode = 0u;
            else if (equalIgnoreCase(value, "tonemix") || equalIgnoreCase(value, "tone_mix")) config.performanceMode = 1u;
            else if (equalIgnoreCase(value, "keysplit") || equalIgnoreCase(value, "key_split")) config.performanceMode = 2u;
            else valid = false;
        } else if (equalIgnoreCase(key, "PerformanceTone2")) {
            valid = number(value, 1, 64, parsed);
            if (valid) config.performanceTone2 = static_cast<std::uint8_t>(parsed);
        } else if (equalIgnoreCase(key, "SplitPoint")) {
            valid = number(value, 1, 60, parsed);
            if (valid) config.splitPoint = static_cast<std::uint8_t>(parsed);
        } else if (equalIgnoreCase(key, "Tone1Level")) {
            valid = number(value, 1, 15, parsed);
            if (valid) config.tone1Level = static_cast<std::uint8_t>(parsed);
        } else if (equalIgnoreCase(key, "Tone2Level")) {
            valid = number(value, 1, 15, parsed);
            if (valid) config.tone2Level = static_cast<std::uint8_t>(parsed);
        } else if (equalIgnoreCase(key, "Tone1Enabled")) {
            valid = booleanValue(value, config.tone1Enabled);
        } else if (equalIgnoreCase(key, "Tone2Enabled")) {
            valid = booleanValue(value, config.tone2Enabled);
        } else if (equalIgnoreCase(key, "AfterTouchModDepth")) {
            valid = number(value, 0, 99, parsed);
            if (valid) config.afterTouchModDepth = static_cast<std::uint8_t>(parsed);
        } else if (equalIgnoreCase(key, "AfterTouchAmpRange")) {
            valid = number(value, 0, 15, parsed);
            if (valid) config.afterTouchAmpRange = static_cast<std::uint8_t>(parsed);
        } else if (equalIgnoreCase(key, "PitchBendRange")) {
            valid = number(value, 0, 12, parsed);
            if (valid) config.pitchBendRange = static_cast<std::uint8_t>(parsed);
        } else if (equalIgnoreCase(key, "PortamentoEnabled")) {
            valid = booleanValue(value, config.portamentoEnabled);
        } else if (equalIgnoreCase(key, "PortamentoTime")) {
            valid = number(value, 0, 99, parsed);
            if (valid) config.portamentoTime = static_cast<std::uint8_t>(parsed);
        } else if (equalIgnoreCase(key, "PortamentoSweep")) {
            valid = booleanValue(value, config.portamentoSweep);
        } else if (equalIgnoreCase(key, "GlideEnabled")) {
            valid = booleanValue(value, config.glideEnabled);
        } else if (equalIgnoreCase(key, "UpperPortamentoEnabled")) {
            valid = booleanValue(value, config.upperPortamentoEnabled);
        } else if (equalIgnoreCase(key, "UpperGlideEnabled")) {
            valid = booleanValue(value, config.upperGlideEnabled);
        } else if (equalIgnoreCase(key, "GlideNote")) {
            valid = number(value, -12, 12, parsed);
            if (valid) config.glideNote = static_cast<std::int8_t>(parsed);
        } else if (equalIgnoreCase(key, "GlideTime")) {
            valid = number(value, 0, 99, parsed);
            if (valid) config.glideTime = static_cast<std::uint8_t>(parsed);
        } else if (equalIgnoreCase(key, "LowerSustainEnabled")) {
            valid = booleanValue(value, config.lowerSustainEnabled);
        } else if (equalIgnoreCase(key, "UpperSustainEnabled")) {
            valid = booleanValue(value, config.upperSustainEnabled);
        } else if (equalIgnoreCase(key, "OperationMemoryEnabled")) {
            valid = booleanValue(value, config.operationMemoryEnabled);
        } else if (equalIgnoreCase(key, "OperationMemorySlot")) {
            valid = number(value, 1, 64, parsed);
            if (valid) config.operationMemorySlot = static_cast<std::uint8_t>(parsed);
        } else if (equalIgnoreCase(key, "OperationMemoryWrite")) {
            valid = booleanValue(value, config.operationMemoryWrite);
        } else if (equalIgnoreCase(key, "OperationMemoryProgramChange")) {
            valid = booleanValue(value, config.operationMemoryProgramChange);
        } else if (equalIgnoreCase(key, "LCDEnabled")) {
            valid = booleanValue(value, config.lcdEnabled);
        } else if (equalIgnoreCase(key, "I2CDevice")) {
            valid = number(value, 0, 6, parsed);
            if (valid) config.i2cDevice = static_cast<std::uint8_t>(parsed);
        } else if (equalIgnoreCase(key, "LCDI2CAddress")) {
            valid = number(value, 0x03, 0x77, parsed);
            if (valid) config.lcdI2cAddress = static_cast<std::uint8_t>(parsed);
        } else if (equalIgnoreCase(key, "LCDColumns")) {
            valid = number(value, 8, 40, parsed);
            if (valid) config.lcdColumns = static_cast<std::uint8_t>(parsed);
        } else if (equalIgnoreCase(key, "LCDRows")) {
            valid = number(value, 2, 4, parsed);
            if (valid) config.lcdRows = static_cast<std::uint8_t>(parsed);
        } else if (equalIgnoreCase(key, "EncoderPinA")) {
            valid = number(value, 0, 53, parsed);
            if (valid) config.encoderPinA = static_cast<std::uint8_t>(parsed);
        } else if (equalIgnoreCase(key, "EncoderPinB")) {
            valid = number(value, 0, 53, parsed);
            if (valid) config.encoderPinB = static_cast<std::uint8_t>(parsed);
        } else if (equalIgnoreCase(key, "EncoderButtonPin")) {
            valid = number(value, 0, 53, parsed);
            if (valid) config.encoderButtonPin = static_cast<std::uint8_t>(parsed);
        } else {
            recognized = false;
        }
        if (recognized && !valid) allRecognizedValuesValid = false;
    }
    return allRecognizedValuesValid;
}

} // namespace minicz
