#include "minicz/operation_memory.h"
#include "minicz/cz1_sysex.h"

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
    normal.raw[3] = 40u;
    normal.raw[6] = 3u;
    normal.raw[7] = 50u;
    normal.raw[8] = 0u;
    normal.raw[11] = 69u; // Internal bank A-6, native CZ-1 program number 64+5.
    require(normal.valid(), "validate CZ-1 NORMAL operation record");
    require(bank.set(0u, normal), "store NORMAL operation memory");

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
    mix.raw[15] = 32u;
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
    split.raw[11] = 1u; // Upper-side chorus flag.
    split.raw[12] = 2u; // KEY SPLIT mode flag.
    split.raw[13] = 24u;
    split.raw[14] = 67u;
    split.raw[15] = 73u;
    split.raw[16] = 15u;
    split.raw[17] = 11u;
    split.raw[18] = 1u;
    split.raw[19] = 0x81u;
    require(split.valid(), "validate CZ-1 KEY SPLIT operation record");
    require(bank.set(63u, split), "store last operation-memory slot");

    std::array<std::uint8_t, 47> sysex{};
    std::size_t sysexLength = 0u;
    require(minicz::CZ1SysEx::encodeOperationMemoryDump(
                split, 3u, sysex.data(), sysex.size(), sysexLength),
            "encode direct CZ-1 0x31 operation-memory dump");
    require(sysexLength == sysex.size(), "operation-memory SysEx has 20-byte nibble payload");
    const auto parsedOperation = minicz::CZ1SysEx::parseOperationMemoryDump(
        sysex.data(), sysexLength);
    require(parsedOperation.valid() && parsedOperation.channel == 3u &&
            parsedOperation.operation.raw == split.raw,
            "round-trip direct CZ-1 operation-memory SysEx");
    require(!minicz::CZ1SysEx::encodeOperationMemoryDump(
                split, 3u, sysex.data(), sysex.size() - 1u, sysexLength),
            "reject short operation-memory SysEx output buffer");
    auto malformedSysEx = sysex;
    malformedSysEx[8] = 0x10u;
    require(minicz::CZ1SysEx::parseOperationMemoryDump(
                malformedSysEx.data(), malformedSysEx.size()).status ==
                minicz::CZ1SysExStatus::InvalidNibble,
            "reject non-nibble operation-memory payload byte");
    malformedSysEx = sysex;
    malformedSysEx[5] = 0x30u;
    require(minicz::CZ1SysEx::parseOperationMemoryDump(
                malformedSysEx.data(), malformedSysEx.size()).status ==
                minicz::CZ1SysExStatus::WrongCommand,
            "reject tone dump command as operation-memory data");

    auto invalid = split;
    invalid.raw[13] = 61u;
    require(!invalid.valid() && !bank.set(10u, invalid),
            "reject split point outside CZ-1 range");
    invalid = mix;
    invalid.raw[14] = 0u;
    require(!bank.set(11u, invalid), "reject zero Tone Mix level");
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
