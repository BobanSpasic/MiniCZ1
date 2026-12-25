#pragma once

#include "minicz/cz1_tone.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace minicz {

// Portable, versioned on-disk representation for all 64 user tone slots.
// Invalid slots are stored with a zero payload. The trailing CRC32 covers
// every preceding byte, including the header and slot-validity flags.
class CZ1ToneBank {
public:
    static constexpr std::size_t ProgramCount = 64;
    static constexpr std::size_t HeaderBytes = 8;
    static constexpr std::size_t SlotBytes = 1 + CZ1Tone::Size;
    static constexpr std::size_t ChecksumBytes = 4;
    static constexpr std::size_t SerializedSize =
        HeaderBytes + ProgramCount * SlotBytes + ChecksumBytes;

    bool set(std::uint8_t program, const CZ1Tone& tone) noexcept;
    bool clear(std::uint8_t program) noexcept;
    bool has(std::uint8_t program) const noexcept;
    bool get(std::uint8_t program, CZ1Tone& tone) const noexcept;
    void setSelectedProgram(std::uint8_t program) noexcept;
    std::uint8_t selectedProgram() const noexcept { return selectedProgram_; }

    bool encode(std::uint8_t* output, std::size_t capacity) const noexcept;
    bool decode(const std::uint8_t* input, std::size_t length) noexcept;

private:
    static std::uint32_t crc32(const std::uint8_t* data, std::size_t length) noexcept;
    std::array<CZ1Tone, ProgramCount> tones_{};
    std::array<bool, ProgramCount> valid_{};
    std::uint8_t selectedProgram_ = 0;
};

} // namespace minicz
