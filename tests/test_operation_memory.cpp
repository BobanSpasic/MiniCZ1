#include "minicz/operation_memory.h"

#include <array>
#include <cstdint>
#include <cstdlib>
#include <iostream>

namespace {
void require(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(1);
    }
}
}

int main() {
    minicz::CZ1OperationMemoryBank bank;

    minicz::CZ1OperationMemory normal{};
    normal.raw[0] = 0u;
    normal.raw[1] = 30u;
    normal.raw[2] = 1u;
    normal.raw[3] = 40u;
    normal.raw[4] = 0x42u; // Glide offset -2 semitones.
    normal.raw[9] = 0x18u; // Portamento and glide ON flags.
    normal.raw[6] = 3u;
    normal.raw[7] = 50u;
    normal.raw[8] = 0u;
    normal.raw[11] = 69u; // Internal bank A-6, native CZ-1 program number 64+5.
    require(normal.valid(), "validate CZ-1 NORMAL operation record");
    require(normal.raw[1] == 30u && normal.raw[2] == 1u &&
            normal.raw[3] == 40u && normal.raw[4] == 0x42u &&
            (normal.raw[9] & 0x18u) == 0x18u,
            "retain native portamento and signed glide parameters");
    require(bank.set(0u, normal), "store NORMAL operation memory");
    std::array<std::uint8_t, minicz::CZ1OperationMemory::EncodedDataBytes> wire{};
    require(normal.encodeData(wire.data(), wire.size()),
            "encode native operation data as 4-bit MIDI nibbles");
    minicz::CZ1OperationMemory decodedOperation{};
    require(decodedOperation.decodeData(wire.data(), wire.size()) &&
            decodedOperation.raw == normal.raw,
            "decode native operation data with low nibble first");
    auto malformedWire = wire;
    malformedWire[3] = 0x10u;
    require(!decodedOperation.decodeData(malformedWire.data(), malformedWire.size()),
            "reject operation data containing a non-nibble byte");
    require(!decodedOperation.decodeData(wire.data(), wire.size() - 1u),
            "reject truncated operation data");


    minicz::CZ1OperationMemory mix{};
    mix.raw[0] = 1u;
    mix.raw[1] = 20u;
    mix.raw[6] = 3u;
    mix.raw[7] = 50u;
    mix.raw[8] = 0u;
    mix.raw[10] = 1u;
    mix.raw[11] = 66u;
    mix.raw[12] = 70u;
    mix.raw[13] = 15u;
    mix.raw[14] = 12u;
    mix.raw[15] = 0x21u; // Fine-tune code for the documented 0..60 value table.
    mix.raw[16] = 0x11u;
    require(mix.valid(), "validate CZ-1 TONE MIX operation record");
    require(bank.set(7u, mix), "store TONE MIX operation memory");

    minicz::CZ1OperationMemory split{};
    split.raw[0] = 2u;
    split.raw[1] = 10u;
    split.raw[6] = 3u;
    split.raw[7] = 50u;
    split.raw[8] = 0u;
    split.raw[10] = 2u;
    split.raw[11] = 0x21u; // Upper chorus + glide ON flags.
    split.raw[9] = 0x10u; // Lower portamento ON flag.
    split.raw[12] = 2u; // KEY SPLIT mode flag.
    split.raw[13] = 24u;
    split.raw[14] = 67u;
    split.raw[15] = 73u;
    split.raw[16] = 15u;
    split.raw[17] = 11u;
    split.raw[18] = 0x82u; // LOWER octave shift -2.
    split.raw[19] = 0x81u;
    require(split.valid(), "validate CZ-1 KEY SPLIT operation record");
    require((split.raw[9] & 0x10u) != 0u && (split.raw[11] & 0x20u) != 0u,
            "retain independent lower/upper pitch effect flags");
    require(bank.set(63u, split), "store last operation-memory slot");

    auto invalid = split;
    invalid.raw[13] = 61u;
    require(!invalid.valid() && !bank.set(10u, invalid),
            "reject split point outside CZ-1 range");
    invalid = mix;
    invalid.raw[14] = 0u;
    require(!bank.set(11u, invalid), "reject zero Tone Mix level");
    invalid = mix;
    invalid.raw[15] = 0x20u;
    require(!invalid.valid(), "reject malformed Tone 2 fine-tune nibble encoding");
    invalid = mix;
    invalid.raw[16] = 0x30u;
    require(!invalid.valid(), "reject Tone 2 coarse pitch outside documented 0..47 range");
    invalid = split;
    invalid.raw[18] = 0x80u;
    require(!invalid.valid(), "reject unsupported Key Split lower octave code");
    invalid = normal;
    invalid.raw[2] = 2u;
    require(!invalid.valid(), "reject invalid portamento sweep flag");
    invalid = normal;
    invalid.raw[4] = 0x4Du;
    require(!invalid.valid(), "reject glide-note offset outside CZ-1 range");
    invalid = normal;
    invalid.raw[9] = 0x20u;
    require(!invalid.valid(), "reject reserved NORMAL effect flag bits");
    require(!bank.set(64u, normal), "reject operation slot outside 64-slot bank");

    bank.setSelectedSlot(63u);
    std::array<std::uint8_t, minicz::CZ1OperationMemoryBank::SerializedSize> bytes{};
    require(bank.encode(bytes.data(), bytes.size()), "serialize operation memory bank");
    require(!bank.encode(bytes.data(), bytes.size() - 1u),
            "reject short operation-bank output buffer");

    minicz::CZ1OperationMemoryBank restored;
    require(restored.decode(bytes.data(), bytes.size()),
            "restore CRC-protected operation memory bank");
    require(restored.selectedSlot() == 63u, "restore selected operation slot");
    require(restored.has(0u) && restored.has(7u) && restored.has(63u) &&
            !restored.has(1u), "restore operation slot validity map");

    minicz::CZ1OperationMemory recovered{};
    require(restored.get(7u, recovered) && recovered.raw == mix.raw,
            "round-trip Tone Mix operation bytes");
    require(restored.get(63u, recovered) && recovered.raw == split.raw,
            "round-trip Key Split operation bytes");

    auto corrupt = bytes;
    corrupt[100] ^= 0x20u;
    minicz::CZ1OperationMemoryBank unchanged;
    require(unchanged.set(4u, normal), "prepare existing operation bank");
    require(!unchanged.decode(corrupt.data(), corrupt.size()),
            "reject corrupted operation-bank checksum");
    require(unchanged.has(4u) && !unchanged.has(0u),
            "failed operation-bank decode is transactional");

    std::cout << "MiniCZ1 operation memory tests passed\n";
    return 0;
}
