#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace minicz {

// Casio CZ native tone payload: 128 synthesis bytes followed by a 16-byte name.
// Raw bytes are retained so undocumented values survive lossless round trips.
struct CZ1Tone {
    static constexpr std::size_t DataBytes = 128;
    static constexpr std::size_t NameBytes = 16;
    static constexpr std::size_t Size = DataBytes + NameBytes;
    std::array<std::uint8_t, Size> raw{};
    const std::uint8_t* synthesisData() const noexcept { return raw.data(); }
    const std::uint8_t* nameData() const noexcept { return raw.data() + DataBytes; }
    bool validNative() const noexcept;
};

class CZ1NibbleCodec {
public:
    static constexpr std::size_t encodedSize(std::size_t n) noexcept { return n * 2u; }
    static bool encode(const std::uint8_t*, std::size_t, std::uint8_t*, std::size_t) noexcept;
    static bool decode(const std::uint8_t*, std::size_t, std::uint8_t*, std::size_t) noexcept;
};

enum class CZ1Wave : std::uint8_t {
    Saw = 0, Square, Pulse, Null, SinePulse, SawPulse, MultiSine, Pulse2
};
enum class CZ1Window : std::uint8_t {
    None = 0, Saw, Triangle, Trapezoid, Pulse, DoubleSaw, DoubleSawAlias6, DoubleSawAlias7
};
enum class CZ1Modulation : std::uint8_t {
    None = 0, NoneAlias1, Ring2, Noise1, Ring1, Ring1Alias5, Ring3, Noise2
};

// Kasploosh's empirically documented 16-bit control word, decoded MSB first.
// Keep raw codes as well as semantic aliases: aliases and reserved bits matter
// for round-trip editing and future discoveries.
struct CZ1WaveConfig {
    std::uint16_t raw = 0;
    CZ1Wave line1 = CZ1Wave::Saw;
    CZ1Wave line2 = CZ1Wave::Saw;
    bool line2Enabled = false;
    CZ1Window window = CZ1Window::None;
    CZ1Modulation modulation = CZ1Modulation::None;
    bool specialModulationOutput = false;
    std::uint8_t reserved = 0;

    static CZ1WaveConfig decode(std::uint16_t word) noexcept;
};

// Decode the four MIDI-safe nibble bytes used for the two-byte wave control word.
bool decodeCZ1WaveConfig(const std::uint8_t encoded[4], CZ1WaveConfig& out) noexcept;

// Copy one native 57-byte oscillator line block to the other. The LINE 1
// block also owns the global modulation/output bits, which are preserved when
// LINE 2 is copied into it.
bool copyCZ1ToneLine(CZ1Tone& tone, std::uint8_t sourceLine,
                     std::uint8_t destinationLine) noexcept;

} // namespace minicz
