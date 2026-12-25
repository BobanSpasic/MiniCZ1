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

    // Casio's direct tone dump is command 0x30. The separate 0x10/0x11
    // and 0x20/0x21 messages are request/transfer controls, not tone payloads.
    // In particular, do not interpret a request's slot bytes as a tone body.
    if (m[5] != 0x30u) {
        result.status = CZ1SysExStatus::WrongCommand;
        return result;
    }
    const std::size_t dataOffset = 6u;
    std::size_t dataBytes = 0u;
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

    // Payload is bounded by the exact frame length above. Every wire byte
    // must be a 4-bit value; the low nibble is transmitted first.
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

CZ1OperationSysExResult CZ1SysEx::parseOperationMemoryDump(
    const std::uint8_t* message, std::size_t size) noexcept {
    CZ1OperationSysExResult result{};
    if (message == nullptr) {
        result.status = CZ1SysExStatus::NullInput;
        return result;
    }
    constexpr std::size_t DataOffset = 6u;
    constexpr std::size_t NibbleBytes = CZ1OperationMemory::Size * 2u;
    constexpr std::size_t FrameSize = DataOffset + NibbleBytes + 1u;
    if (size != FrameSize) {
        result.status = CZ1SysExStatus::BadLength;
        return result;
    }
    if (message[0] != 0xF0u || message[size - 1u] != 0xF7u) {
        result.status = CZ1SysExStatus::BadFraming;
        return result;
    }
    if (message[1] != 0x44u) {
        result.status = CZ1SysExStatus::WrongManufacturer;
        return result;
    }
    if (message[2] != 0u || message[3] != 0u ||
        (message[4] & 0xF0u) != 0x70u) {
        result.status = CZ1SysExStatus::WrongModel;
        return result;
    }
    if (message[5] != 0x31u) {
        result.status = CZ1SysExStatus::WrongCommand;
        return result;
    }
    for (std::size_t i = 0; i < NibbleBytes; ++i) {
        if (message[DataOffset + i] > 0x0Fu) {
            result.status = CZ1SysExStatus::InvalidNibble;
            return result;
        }
    }
    if (!CZ1NibbleCodec::decode(message + DataOffset, NibbleBytes,
                                result.operation.raw.data(),
                                result.operation.raw.size())) {
        result.status = CZ1SysExStatus::InvalidNibble;
        return result;
    }
    if (!result.operation.valid()) {
        result.status = CZ1SysExStatus::InvalidOperation;
        return result;
    }
    result.channel = static_cast<std::uint8_t>(message[4] & 0x0Fu);
    result.status = CZ1SysExStatus::Ok;
    return result;
}

bool CZ1SysEx::encodeOperationMemoryDump(
    const CZ1OperationMemory& operation, std::uint8_t channel,
    std::uint8_t* output, std::size_t capacity,
    std::size_t& written) noexcept {
    written = 0u;
    if (output == nullptr || channel > 15u || !operation.valid()) return false;
    constexpr std::size_t DataOffset = 6u;
    constexpr std::size_t NibbleBytes = CZ1OperationMemory::Size * 2u;
    constexpr std::size_t FrameSize = DataOffset + NibbleBytes + 1u;
    if (capacity < FrameSize) return false;
    output[0] = 0xF0u;
    output[1] = 0x44u;
    output[2] = 0x00u;
    output[3] = 0x00u;
    output[4] = static_cast<std::uint8_t>(0x70u | channel);
    output[5] = 0x31u;
    if (!CZ1NibbleCodec::encode(operation.raw.data(), operation.raw.size(),
                                output + DataOffset, capacity - DataOffset))
        return false;
    output[FrameSize - 1u] = 0xF7u;
    written = FrameSize;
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
