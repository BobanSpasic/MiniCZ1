#include "minicz/tone_bank.h"

#include <array>
#include <cstdint>
#include <cstdlib>
#include <iostream>

namespace {
void require(bool ok, const char* message) {
    if (!ok) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(1);
    }
}
}

int main() {
    minicz::CZ1ToneBank bank;
    minicz::CZ1Tone tone{};
    for (std::size_t i = 0; i < tone.raw.size(); ++i)
        tone.raw[i] = static_cast<std::uint8_t>((i * 29u + 7u) & 0xFFu);
    require(bank.set(0u, tone), "store first tone");
    auto second = tone;
    second.raw[135] = 'Z';
    require(bank.set(63u, second), "store last tone slot");
    require(!bank.set(64u, tone), "reject slot outside bank");

    std::array<std::uint8_t, minicz::CZ1ToneBank::SerializedSize> bytes{};
    require(bank.encode(bytes.data(), bytes.size()), "serialize bank");
    require(!bank.encode(bytes.data(), bytes.size() - 1u), "reject short output buffer");

    minicz::CZ1ToneBank restored;
    require(restored.decode(bytes.data(), bytes.size()), "deserialize valid bank");
    require(restored.has(0u) && restored.has(63u) && !restored.has(1u),
            "restore slot validity map");
    minicz::CZ1Tone recovered{};
    require(restored.get(0u, recovered) && recovered.raw == tone.raw,
            "round-trip first tone bytes");
    require(restored.get(63u, recovered) && recovered.raw == second.raw,
            "round-trip last tone bytes");
    require(!restored.get(1u, recovered), "empty slot has no tone");

    auto corrupt = bytes;
    corrupt[100] ^= 0x40u;
    minicz::CZ1ToneBank unchanged;
    require(unchanged.set(7u, tone), "prepare existing destination state");
    require(!unchanged.decode(corrupt.data(), corrupt.size()),
            "reject corrupted bank checksum");
    require(unchanged.has(7u) && !unchanged.has(0u),
            "failed decode leaves existing bank untouched");

    corrupt = bytes;
    corrupt[4] = 2u;
    require(!restored.decode(corrupt.data(), corrupt.size()),
            "reject unsupported format version");

    std::cout << "MiniCZ1 tone bank tests passed\n";
    return 0;
}
