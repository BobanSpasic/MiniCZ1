#include "minicz/cz1_tone.h"

namespace minicz {

bool CZ1Tone::validNative() const noexcept {
    const auto* b = raw.data();
    if ((b[0] & 0xF0u) != 0u || (b[0] >> 2u) > 2u ||
        b[1] > 1u || (b[2] & 0x03u) != 0u || b[3] > 47u)
        return false;
    constexpr std::uint8_t endOffsets[2][3] = {{54u, 37u, 20u}, {111u, 94u, 77u}};
    for (std::size_t line = 0; line < 2u; ++line) {
        const std::size_t offset = line == 0u ? 0u : 57u;
        const std::uint8_t attenuation = b[16u + offset];
        if ((attenuation & 0x0Fu) > 9u || (attenuation >> 4u) > 14u ||
            b[18u + offset] > 9u)
            return false;
        for (const auto endOffset : endOffsets[line])
            if ((b[endOffset] & 0x08u) != 0u) return false;
    }
    return true;
}


bool copyCZ1ToneLine(CZ1Tone& tone, std::uint8_t sourceLine,
                     std::uint8_t destinationLine) noexcept {
    if (sourceLine > 1u || destinationLine > 1u || sourceLine == destinationLine)
        return false;
    constexpr std::size_t lineBytes = 57u;
    constexpr std::size_t lineOffset[2] = {14u, 71u};
    const std::uint8_t globalModulation = tone.raw[15] & 0x3Cu;
    for (std::size_t i = 0; i < lineBytes; ++i)
        tone.raw[lineOffset[destinationLine] + i] = tone.raw[lineOffset[sourceLine] + i];
    if (destinationLine == 0u)
        tone.raw[15] = static_cast<std::uint8_t>((tone.raw[15] & 0xC3u) | globalModulation);
    return true;
}

bool CZ1NibbleCodec::encode(const std::uint8_t* in, std::size_t n,
                            std::uint8_t* out, std::size_t cap) noexcept {
    if ((!in && n) || (!out && n) || cap < encodedSize(n)) return false;
    for (std::size_t i = 0; i < n; ++i) {
        out[2*i] = static_cast<std::uint8_t>(in[i] & 0x0Fu);
        out[2*i+1] = static_cast<std::uint8_t>((in[i] >> 4u) & 0x0Fu);
    }
    return true;
}

bool CZ1NibbleCodec::decode(const std::uint8_t* in, std::size_t n,
                            std::uint8_t* out, std::size_t cap) noexcept {
    if ((n & 1u) || (!in && n) || (!out && n) || cap < n/2u) return false;
    for (std::size_t i = 0; i < n; i += 2u) {
        if (in[i] > 0x0Fu || in[i+1] > 0x0Fu) return false;
        out[i/2u] = static_cast<std::uint8_t>(in[i] | (in[i+1] << 4u));
    }
    return true;
}

CZ1WaveConfig CZ1WaveConfig::decode(std::uint16_t word) noexcept {
    CZ1WaveConfig c{};
    c.raw = word;
    c.line1 = static_cast<CZ1Wave>((word >> 13u) & 0x07u);
    c.line2 = static_cast<CZ1Wave>((word >> 10u) & 0x07u);
    c.line2Enabled = ((word >> 9u) & 1u) != 0;
    c.window = static_cast<CZ1Window>((word >> 6u) & 0x07u);
    c.modulation = static_cast<CZ1Modulation>((word >> 3u) & 0x07u);
    c.specialModulationOutput = ((word >> 2u) & 1u) != 0;
    c.reserved = static_cast<std::uint8_t>(word & 0x03u);
    return c;
}

bool decodeCZ1WaveConfig(const std::uint8_t encoded[4], CZ1WaveConfig& out) noexcept {
    if (!encoded) return false;
    std::uint8_t bytes[2]{};
    if (!CZ1NibbleCodec::decode(encoded, 4u, bytes, sizeof(bytes))) return false;
    out = CZ1WaveConfig::decode(static_cast<std::uint16_t>(
        (static_cast<std::uint16_t>(bytes[0]) << 8u) | bytes[1]));
    return true;
}

} // namespace minicz
