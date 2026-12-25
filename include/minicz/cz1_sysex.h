#pragma once

#include "minicz/cz1_tone.h"
#include "minicz/operation_memory.h"

#include <cstddef>
#include <cstdint>

namespace minicz {

enum class CZ1SysExStatus : std::uint8_t {
    Ok,
    NullInput,
    BadLength,
    BadFraming,
    WrongManufacturer,
    WrongModel,
    WrongCommand,
    InvalidNibble,
    InvalidTone,
    InvalidOperation
};

enum class CZ1SysExFormat : std::uint8_t {
    Legacy128,
    Native144
};

struct CZ1OperationSysExResult {
    CZ1SysExStatus status = CZ1SysExStatus::BadLength;
    std::uint8_t channel = 0;
    CZ1OperationMemory operation{};
    bool valid() const noexcept { return status == CZ1SysExStatus::Ok; }
};

struct CZ1SysExResult {
    CZ1SysExStatus status = CZ1SysExStatus::BadLength;
    CZ1SysExFormat format = CZ1SysExFormat::Native144;
    std::uint8_t channel = 0;
    CZ1Tone tone{};
    bool valid() const noexcept { return status == CZ1SysExStatus::Ok; }
};

// Parses complete Casio CZ tone dump frames. It deliberately does not parse
// request/acknowledgement handshakes or a stream of interleaved MIDI bytes.
class CZ1SysEx {
public:
    // Accepted direct tone-dump frames:
    // F0 44 00 00 7n 30 <256|288 nibble bytes> F7
    // Request/acknowledgement messages (0x10/0x11, 0x20/0x21) are
    // control frames and are deliberately not parsed as tone payloads.
    static CZ1SysExResult parseToneDump(const std::uint8_t* message,
                                        std::size_t size) noexcept;
    // Direct CZ-1 operation-memory dump: F0 44 00 00 7n 31 <40 nibbles> F7.
    static CZ1OperationSysExResult parseOperationMemoryDump(
        const std::uint8_t* message, std::size_t size) noexcept;
    // Encode a direct 0x30 tone dump. Request/acknowledgement sequencing is separate.
    // Returns false for an unsupported command/format, invalid native tone,
    // null output, or insufficient capacity. `written` is zero on failure.
    static bool encodeOperationMemoryDump(const CZ1OperationMemory& operation,
                                          std::uint8_t channel,
                                          std::uint8_t* output,
                                          std::size_t capacity,
                                          std::size_t& written) noexcept;
    static bool encodeToneDump(const CZ1Tone& tone, std::uint8_t channel,
                               CZ1SysExFormat format, std::uint8_t command,
                               std::uint8_t* output, std::size_t capacity,
                               std::size_t& written) noexcept;
};

} // namespace minicz
