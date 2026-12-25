#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace minicz {

// Lossless 20-byte CZ-1 operation-memory record. The record follows the
// NORMAL / TONE MIX / KEY SPLIT layouts in the Casio CZ-1 MIDI specification.
// Bytes are logical operation data, not MIDI-expanded nibbles.
class CZ1OperationMemory {
public:
    static constexpr std::size_t Size = 20;
    std::array<std::uint8_t, Size> raw{};

    std::uint8_t mode() const noexcept { return raw[0]; }
    static constexpr std::size_t EncodedDataBytes = Size * 2u;
    bool valid() const noexcept;
    // Casio transmits each operation byte as low nibble then high nibble.
    bool encodeData(std::uint8_t* output, std::size_t capacity) const noexcept;
    bool decodeData(const std::uint8_t* input, std::size_t length) noexcept;
};

// MiniCZ1's own CRC-protected 64-slot operation-memory file. This container
// is deliberately distinct from Casio's 20-byte MIDI operation-data record.
class CZ1OperationMemoryBank {
public:
    static constexpr std::size_t SlotCount = 64;
    static constexpr std::size_t HeaderBytes = 8;
    static constexpr std::size_t SlotBytes = 1 + CZ1OperationMemory::Size;
    static constexpr std::size_t ChecksumBytes = 4;
    static constexpr std::size_t SerializedSize =
        HeaderBytes + SlotCount * SlotBytes + ChecksumBytes;

    bool set(std::uint8_t slot, const CZ1OperationMemory& operation) noexcept;
    bool clear(std::uint8_t slot) noexcept;
    bool has(std::uint8_t slot) const noexcept;
    bool get(std::uint8_t slot, CZ1OperationMemory& operation) const noexcept;
    void setSelectedSlot(std::uint8_t slot) noexcept;
    std::uint8_t selectedSlot() const noexcept { return selectedSlot_; }

    bool encode(std::uint8_t* output, std::size_t capacity) const noexcept;
    bool decode(const std::uint8_t* input, std::size_t length) noexcept;

private:
    static std::uint32_t crc32(const std::uint8_t* data, std::size_t length) noexcept;
    std::array<CZ1OperationMemory, SlotCount> operations_{};
    std::array<bool, SlotCount> valid_{};
    std::uint8_t selectedSlot_ = 0;
};

} // namespace minicz
