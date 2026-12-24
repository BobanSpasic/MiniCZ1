#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace minicz {

// Casio CZ native tone payload: 128 synthesis bytes followed by 16 name bytes.
// Raw bytes are deliberately retained so undocumented fields survive round trips.
struct CZ1Tone {
    static constexpr std::size_t DataBytes = 128;
    static constexpr std::size_t NameBytes = 16;
    static constexpr std::size_t Size = DataBytes + NameBytes;

    std::array<std::uint8_t, Size> raw{};

    const std::uint8_t* synthesisData() const noexcept { return raw.data(); }
    const std::uint8_t* nameData() const noexcept { return raw.data() + DataBytes; }
};

// Casio SysEx transports each logical byte as low nibble first, then high nibble.
// Each nibble is sent as a 7-bit-safe MIDI data byte (0x00..0x0F).
class CZ1NibbleCodec {
public:
    static constexpr std::size_t encodedSize(std::size_t decodedBytes) noexcept {
        return decodedBytes * 2u;
    }

    // Returns false for insufficient output capacity or non-nibble input bytes.
    static bool encode(const std::uint8_t* input, std::size_t inputSize,
                       std::uint8_t* output, std::size_t outputCapacity) noexcept;

    // Returns false for odd input size, insufficient output capacity, or bytes > 0x0F.
    static bool decode(const std::uint8_t* input, std::size_t inputSize,
                       std::uint8_t* output, std::size_t outputCapacity) noexcept;
};

} // namespace minicz
