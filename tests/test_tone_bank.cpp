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
    tone.raw[0] = 0u;
    tone.raw[1] = 0u;
    tone.raw[2] &= 0xFCu;
    tone.raw[3] %= 48u;
    for (const std::size_t off : {std::size_t{0}, std::size_t{57}}) {
        tone.raw[16u + off] = 0xE9u;
        tone.raw[18u + off] = 9u;
    }
    for (const std::size_t end : {std::size_t{20}, std::size_t{37}, std::size_t{54},
                                  std::size_t{77}, std::size_t{94}, std::size_t{111}})
        tone.raw[end] &= 0xF7u;
    require(tone.validNative(), "test fixture is a valid native CZ tone");
    auto invalidTone = tone;
    invalidTone.raw[1] = 2u;
    require(!bank.set(2u, invalidTone), "reject invalid native tone");
    require(bank.set(0u, tone), "store first tone");
    auto second = tone;
    second.raw[135] = 'Z';
    require(bank.set(63u, second), "store last tone slot");
    bank.setSelectedProgram(63u);
    require(!bank.set(64u, tone), "reject slot outside bank");

    std::array<std::uint8_t, minicz::CZ1ToneBank::SerializedSize> bytes{};
    require(bank.encode(bytes.data(), bytes.size()), "serialize bank");
    require(!bank.encode(bytes.data(), bytes.size() - 1u), "reject short output buffer");

    auto invalidPayload = bytes;
    invalidPayload[minicz::CZ1ToneBank::HeaderBytes + 1u + 1u] = 2u;
    auto recalculateCrc = [](std::uint8_t* data, std::size_t length) {
        std::uint32_t value = 0xFFFFFFFFu;
        for (std::size_t i = 0; i < length; ++i) {
            value ^= data[i];
            for (unsigned bit = 0; bit < 8u; ++bit)
                value = (value >> 1u) ^ (0xEDB88320u & (0u - (value & 1u)));
        }
        return ~value;
    };
    const std::uint32_t invalidChecksum =
        recalculateCrc(invalidPayload.data(), invalidPayload.size() - 4u);
    for (unsigned i = 0; i < 4u; ++i)
        invalidPayload[invalidPayload.size() - 4u + i] =
            static_cast<std::uint8_t>(invalidChecksum >> (8u * i));
    minicz::CZ1ToneBank invalidRestore;
    require(!invalidRestore.decode(invalidPayload.data(), invalidPayload.size()),
            "reject bank containing an invalid native tone even with a valid CRC");

    minicz::CZ1ToneBank restored;
    require(restored.decode(bytes.data(), bytes.size()), "deserialize valid bank");
    require(restored.selectedProgram() == 63u, "restore selected program metadata");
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

    auto legacy = bytes;
    legacy[4] = 1u;
    legacy[6] = 64u;
    legacy[7] = 0u;
    auto crc = [](const std::uint8_t* data, std::size_t length) {
        std::uint32_t value = 0xFFFFFFFFu;
        for (std::size_t i = 0; i < length; ++i) {
            value ^= data[i];
            for (unsigned bit = 0; bit < 8u; ++bit)
                value = (value >> 1u) ^ (0xEDB88320u & (0u - (value & 1u)));
        }
        return ~value;
    };
    const std::uint32_t checksum = crc(legacy.data(), legacy.size() - 4u);
    for (unsigned i = 0; i < 4u; ++i)
        legacy[legacy.size() - 4u + i] = static_cast<std::uint8_t>(checksum >> (8u * i));
    minicz::CZ1ToneBank legacyRestored;
    require(legacyRestored.decode(legacy.data(), legacy.size()), "read legacy version 1 bank");
    require(legacyRestored.selectedProgram() == 0u && legacyRestored.has(63u), "legacy bank defaults selected program to zero");

    corrupt = bytes;
    corrupt[4] = 3u;
    require(!restored.decode(corrupt.data(), corrupt.size()), "reject unsupported format version");

    std::cout << "MiniCZ1 tone bank tests passed\n";
    return 0;
}
