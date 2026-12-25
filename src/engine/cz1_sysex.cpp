#include "minicz/cz1_sysex.h"


namespace minicz {

CZ1SysExResult CZ1SysEx::parseToneDump(const std::uint8_t* m,
                                       std::size_t size) noexcept {
    CZ1SysExResult result{};
    if (!m) {
        result.status = CZ1SysExStatus::NullInput;
        return result;
    }
    if (size < 7u) {
        result.status = CZ1SysExStatus::BadLength;
        return result;
    }
    if (m[0] != 0xF0u || m[size - 1u] != 0xF7u) {
        result.status = CZ1SysExStatus::BadFraming;
        return result;
    }
    if (m[1] != 0x44u) {
        result.status = CZ1SysExStatus::WrongManufacturer;
        return result;
    }
    if (m[2] != 0u || m[3] != 0u || (m[4] & 0xF0u) != 0x70u) {
        result.status = CZ1SysExStatus::WrongModel;
        return result;
    }

    std::size_t dataOffset = 0u;
    std::size_t dataBytes = 0u;
    if (m[5] == 0x30u) {
        dataOffset = 6u;
        if (size == 263u) {
            result.format = CZ1SysExFormat::Legacy128;
            dataBytes = 256u;
        } else if (size == 295u) {
            result.format = CZ1SysExFormat::Native144;
            dataBytes = 288u;
        } else {
            result.status = CZ1SysExStatus::BadLength;
            return result;
        }
    } else if (m[5] == 0x20u || m[5] == 0x21u) {
        if (size < 8u || m[6] >= 64u) {
            result.status = size < 8u ? CZ1SysExStatus::BadLength :
                                        CZ1SysExStatus::BadFraming;
            return result;
        }
        result.slot = m[6];
        dataOffset = 7u;
        if (m[5] == 0x20u && size == 264u) {
            result.format = CZ1SysExFormat::Legacy128;
            dataBytes = 256u;
        } else if (m[5] == 0x21u && size == 296u) {
            result.format = CZ1SysExFormat::Native144;
            dataBytes = 288u;
        } else {
            result.status = CZ1SysExStatus::BadLength;
            return result;
        }
    } else {
        result.status = CZ1SysExStatus::WrongCommand;
        return result;
    }

    for (std::size_t i = 0; i < dataBytes; ++i) {
        if (m[dataOffset + i] > 0x0Fu) {
            result.status = CZ1SysExStatus::InvalidNibble;
            return result;
        }
    }
    const std::size_t decodedBytes = dataBytes / 2u;
    if (!CZ1NibbleCodec::decode(m + dataOffset, dataBytes,
                                result.tone.raw.data(), result.tone.raw.size())) {
        result.status = CZ1SysExStatus::InvalidNibble;
        return result;
    }
    if (decodedBytes == CZ1Tone::Size && !result.tone.validNative()) {
        result.status = CZ1SysExStatus::InvalidTone;
        return result;
    }
    if (decodedBytes == CZ1Tone::DataBytes) {
        for (std::size_t i = CZ1Tone::DataBytes; i < CZ1Tone::Size; ++i)
            result.tone.raw[i] = static_cast<std::uint8_t>(' ');
    }
    result.channel = static_cast<std::uint8_t>(m[4] & 0x0Fu);
    result.status = CZ1SysExStatus::Ok;
    return result;
}

bool CZ1SysEx::parseToneBank(const std::uint8_t* input, std::size_t length,
                             CZ1Tone* tones, std::size_t capacity,
                             std::size_t& count) noexcept {
    count = 0u;
    if (!input || !tones || length == 0u || capacity == 0u ||
        capacity > MaxBankTones) return false;

    // Validate the complete concatenated file first. Reparse on the second
    // pass so a 64-tone import does not consume a 9 KiB temporary stack array.
    std::size_t offset = 0u;
    std::size_t parsed = 0u;
    while (offset < length) {
        if (parsed >= capacity || input[offset] != 0xF0u) return false;
        std::size_t end = offset + 1u;
        while (end < length && input[end] != 0xF7u) ++end;
        if (end >= length) return false;
        const CZ1SysExResult result = parseToneDump(input + offset, end - offset + 1u);
        if (!result.valid() || result.slot != 0xFFu) return false;
        ++parsed;
        offset = end + 1u;
    }
    if (parsed == 0u) return false;

    offset = 0u;
    for (std::size_t i = 0; i < parsed; ++i) {
        std::size_t end = offset + 1u;
        while (end < length && input[end] != 0xF7u) ++end;
        const CZ1SysExResult result = parseToneDump(input + offset, end - offset + 1u);
        tones[i] = result.tone;
        offset = end + 1u;
    }
    count = parsed;
    return true;
}

bool CZ1SysEx::encodeToneBank(const CZ1Tone* tones, std::size_t count,
                              std::uint8_t channel, CZ1SysExFormat format,
                              std::uint8_t* output, std::size_t capacity,
                              std::size_t& written) noexcept {
    written = 0u;
    if (!tones || !output || count == 0u || count > MaxBankTones) return false;
    const std::size_t frameSize = format == CZ1SysExFormat::Native144 ? 295u :
        format == CZ1SysExFormat::Legacy128 ? 263u : 0u;
    if (frameSize == 0u || count > capacity / frameSize) return false;
    for (std::size_t i = 0; i < count; ++i) {
        std::size_t frameWritten = 0u;
        if (!encodeToneDump(tones[i], channel, format, 0x30u,
                            output + written, capacity - written, frameWritten)) {
            written = 0u;
            return false;
        }
        written += frameWritten;
    }
    return true;
}

bool CZ1SysEx::encodeToneReceiveFrame(const CZ1Tone& tone, std::uint8_t channel,
                                          std::uint8_t slot, CZ1SysExFormat format,
                                          std::uint8_t* output, std::size_t capacity,
                                          std::size_t& written) noexcept {
    written = 0u;
    if (!output || channel > 15u || slot >= 64u) return false;
    if (format != CZ1SysExFormat::Legacy128 &&
        format != CZ1SysExFormat::Native144) return false;
    const bool native = format == CZ1SysExFormat::Native144;
    if (native && !tone.validNative()) return false;
    const std::size_t rawBytes = native ? CZ1Tone::Size : CZ1Tone::DataBytes;
    const std::size_t dataBytes = rawBytes * 2u;
    const std::size_t frameSize = 8u + dataBytes;
    if (capacity < frameSize) return false;
    output[0] = 0xF0u; output[1] = 0x44u;
    output[2] = 0u; output[3] = 0u;
    output[4] = static_cast<std::uint8_t>(0x70u | channel);
    output[5] = native ? 0x21u : 0x20u;
    output[6] = slot;
    if (!CZ1NibbleCodec::encode(tone.raw.data(), rawBytes,
                                output + 7u, capacity - 7u)) return false;
    output[frameSize - 1u] = 0xF7u;
    written = frameSize;
    return true;
}

bool CZ1SysEx::encodeToneDump(const CZ1Tone& tone, std::uint8_t channel,
                              CZ1SysExFormat format, std::uint8_t command,
                              std::uint8_t* output, std::size_t capacity,
                              std::size_t& written) noexcept {
    written = 0u;
    if (!output || channel > 15u) return false;
    if (format != CZ1SysExFormat::Legacy128 &&
        format != CZ1SysExFormat::Native144) return false;
    if (command != 0x30u) return false;
    const bool native = format == CZ1SysExFormat::Native144;
    if (native && !tone.validNative()) return false;

    const std::size_t rawBytes = native ? CZ1Tone::Size : CZ1Tone::DataBytes;
    const std::size_t nibbleBytes = rawBytes * 2u;
    const std::size_t dataOffset = 6u;
    const std::size_t frameSize = dataOffset + nibbleBytes + 1u;
    if (capacity < frameSize) return false;

    output[0] = 0xF0u;
    output[1] = 0x44u;
    output[2] = 0x00u;
    output[3] = 0x00u;
    output[4] = static_cast<std::uint8_t>(0x70u | channel);
    output[5] = command;
    if (!CZ1NibbleCodec::encode(tone.raw.data(), rawBytes,
                                output + dataOffset, capacity - dataOffset))
        return false;
    output[frameSize - 1u] = 0xF7u;
    written = frameSize;
    return true;
}

} // namespace minicz
