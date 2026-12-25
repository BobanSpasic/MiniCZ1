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
};

} // namespace minicz
