#include "minicz/cz1_tone.h"

namespace minicz {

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
