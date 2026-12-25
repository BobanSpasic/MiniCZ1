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
    std::uint8_t slot = 0xFFu; // 0xFF for direct 0x30 tone dumps.
    CZ1Tone tone{};
    bool valid() const noexcept { return status == CZ1SysExStatus::Ok; }
};

// Parses complete Casio CZ tone dump frames. It deliberately does not parse
// request/acknowledgement handshakes or a stream of interleaved MIDI bytes.
class CZ1SysEx {
public:
    // Accepted tone frames:
    // Direct: F0 44 00 00 7n 30 <256|288 nibble bytes> F7
    // Slot-addressed receive: F0 44 00 00 7n 20|21 <slot> <payload> F7
    static CZ1SysExResult parseToneDump(const std::uint8_t* message,
                                        std::size_t size) noexcept;
    // Parse/encode concatenated direct 0x30 tone dumps (up to 64 frames).
    // Slot-addressed 0x20/0x21 frames are parsed individually, not bank-compacted.
    // This is a Casio .syx tone bank, not an operation-memory transfer stream.
    static constexpr std::size_t MaxBankTones = 64u;
    static bool parseToneBank(const std::uint8_t* input, std::size_t length,
                              CZ1Tone* tones, std::size_t capacity,
                              std::size_t& count) noexcept;
    static bool encodeToneBank(const CZ1Tone* tones, std::size_t count,
                               std::uint8_t channel, CZ1SysExFormat format,
                               std::uint8_t* output, std::size_t capacity,
                               std::size_t& written) noexcept;
    // Encode a direct 0x30 tone dump. Request/acknowledgement sequencing is separate.
    static bool encodeToneReceiveFrame(const CZ1Tone& tone, std::uint8_t channel,
                                       std::uint8_t slot, CZ1SysExFormat format,
                                       std::uint8_t* output, std::size_t capacity,
                                       std::size_t& written) noexcept;
    // Returns false for an unsupported command/format, invalid native tone,
    // null output, or insufficient capacity. `written` is zero on failure.
    static bool encodeToneDump(const CZ1Tone& tone, std::uint8_t channel,
                               CZ1SysExFormat format, std::uint8_t command,
                               std::uint8_t* output, std::size_t capacity,
                               std::size_t& written) noexcept;
};

} // namespace minicz
