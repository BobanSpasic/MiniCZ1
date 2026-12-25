#pragma once

#include "minicz/cz1_tone.h"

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
    InvalidTone
};

enum class CZ1SysExFormat : std::uint8_t {
    Legacy128,
    Native144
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
    // Accepted frames:
    // F0 44 00 00 7n 30 <256|288 nibble bytes> F7
    // F0 44 00 00 7n 20|21 60 <256|288 nibble bytes> F7
    static CZ1SysExResult parseToneDump(const std::uint8_t* message,
                                        std::size_t size) noexcept;
    // Encode a direct 0x30 dump or a transfer payload (0x20 legacy / 0x21 native).
    // Returns false for an unsupported command/format, invalid native tone,
    // null output, or insufficient capacity. `written` is zero on failure.
    static bool encodeToneDump(const CZ1Tone& tone, std::uint8_t channel,
                               CZ1SysExFormat format, std::uint8_t command,
                               std::uint8_t* output, std::size_t capacity,
                               std::size_t& written) noexcept;
};

} // namespace minicz
