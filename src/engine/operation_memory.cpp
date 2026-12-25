#include "minicz/operation_memory.h"
#include "minicz/cz1_tone.h"

#include <algorithm>

namespace minicz {
namespace {
constexpr std::uint8_t Magic[4] = {'M', 'C', 'Z', 'O'};
constexpr std::uint16_t Version = 1u;

void put16(std::uint8_t* p, std::uint16_t value) noexcept {
    p[0] = static_cast<std::uint8_t>(value & 0xFFu);
    p[1] = static_cast<std::uint8_t>(value >> 8u);
}
std::uint16_t get16(const std::uint8_t* p) noexcept {
    return static_cast<std::uint16_t>(p[0] |
        (static_cast<std::uint16_t>(p[1]) << 8u));
}
void put32(std::uint8_t* p, std::uint32_t value) noexcept {
    for (unsigned i = 0; i < 4u; ++i)
        p[i] = static_cast<std::uint8_t>(value >> (8u * i));
}
std::uint32_t get32(const std::uint8_t* p) noexcept {
    std::uint32_t value = 0;
    for (unsigned i = 0; i < 4u; ++i)
        value |= static_cast<std::uint32_t>(p[i]) << (8u * i);
    return value;
}
} // namespace

bool CZ1OperationMemory::valid() const noexcept {
    const std::uint8_t glideMagnitude = static_cast<std::uint8_t>(raw[4] & 0x3Fu);
    if (raw[0] > 2u || raw[1] > 99u || raw[2] > 1u || raw[3] > 99u ||
        (raw[4] & 0x80u) != 0u || glideMagnitude > 12u ||
        raw[5] > 1u || raw[6] > 12u || raw[7] > 99u || raw[8] > 15u)
        return false;

    if (raw[0] == 1u) { // TONE MIX
        const std::uint8_t fineLow = static_cast<std::uint8_t>(raw[15] & 0x0Fu);
        const std::uint8_t coarse = static_cast<std::uint8_t>(raw[16] & 0x3Fu);
        const bool coarseSignValid = (raw[16] & 0x80u) == 0u &&
            (coarse <= 47u);
        return (raw[10] & 0x07u) == 1u && raw[9] <= 63u &&
               raw[11] < 128u && raw[12] < 128u &&
               raw[13] >= 1u && raw[13] <= 15u &&
               raw[14] >= 1u && raw[14] <= 15u &&
               raw[15] < 64u && fineLow >= 1u &&
               coarseSignValid;
    }
    if (raw[0] == 2u) { // KEY SPLIT
        const auto octaveShiftValid = [](std::uint8_t value) noexcept {
            return value == 0u || value == 0x81u || value == 0x82u;
        };
        return (raw[10] & 0x07u) == 2u && raw[9] <= 63u &&
               raw[11] <= 63u && (raw[12] & 0x07u) == 2u &&
               raw[13] >= 1u && raw[13] <= 60u &&
               raw[14] < 128u && raw[15] < 128u &&
               raw[16] >= 1u && raw[16] <= 15u &&
               raw[17] >= 1u && raw[17] <= 15u &&
               octaveShiftValid(raw[18]) && octaveShiftValid(raw[19]);
    }
    return (raw[10] & 0x07u) == 0u && raw[9] <= 31u && raw[11] < 128u;
}


bool CZ1OperationMemory::encodeData(std::uint8_t* output,
                                    std::size_t capacity) const noexcept {
    if (!output || capacity < EncodedDataBytes || !valid()) return false;
    return CZ1NibbleCodec::encode(raw.data(), raw.size(), output, capacity);
}

bool CZ1OperationMemory::decodeData(const std::uint8_t* input,
                                    std::size_t length) noexcept {
    if (!input || length != EncodedDataBytes) return false;
    CZ1OperationMemory candidate{};
    if (!CZ1NibbleCodec::decode(input, length, candidate.raw.data(), candidate.raw.size()) ||
        !candidate.valid()) return false;
    *this = candidate;
    return true;
}

bool CZ1OperationMemoryBank::set(std::uint8_t slot,
                                 const CZ1OperationMemory& operation) noexcept {
    if (slot >= SlotCount || !operation.valid()) return false;
    operations_[slot] = operation;
    valid_[slot] = true;
    return true;
}

bool CZ1OperationMemoryBank::clear(std::uint8_t slot) noexcept {
    if (slot >= SlotCount) return false;
    operations_[slot] = CZ1OperationMemory{};
    valid_[slot] = false;
    return true;
}

bool CZ1OperationMemoryBank::has(std::uint8_t slot) const noexcept {
    return slot < SlotCount && valid_[slot];
}

bool CZ1OperationMemoryBank::get(std::uint8_t slot,
                                 CZ1OperationMemory& operation) const noexcept {
    if (!has(slot)) return false;
    operation = operations_[slot];
    return true;
}

void CZ1OperationMemoryBank::setSelectedSlot(std::uint8_t slot) noexcept {
    if (slot < SlotCount) selectedSlot_ = slot;
}

std::uint32_t CZ1OperationMemoryBank::crc32(const std::uint8_t* data,
                                            std::size_t length) noexcept {
    std::uint32_t crc = 0xFFFFFFFFu;
    for (std::size_t i = 0; i < length; ++i) {
        crc ^= data[i];
        for (unsigned bit = 0; bit < 8u; ++bit)
            crc = (crc >> 1u) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}

bool CZ1OperationMemoryBank::encode(std::uint8_t* output,
                                    std::size_t capacity) const noexcept {
    if (output == nullptr || capacity < SerializedSize) return false;
    for (unsigned i = 0; i < 4u; ++i) output[i] = Magic[i];
    put16(output + 4u, Version);
    output[6] = selectedSlot_;
    output[7] = 0u;

    std::size_t offset = HeaderBytes;
    for (std::size_t slot = 0; slot < SlotCount; ++slot) {
        output[offset++] = valid_[slot] ? 1u : 0u;
        for (std::size_t i = 0; i < CZ1OperationMemory::Size; ++i)
            output[offset++] = valid_[slot] ? operations_[slot].raw[i] : 0u;
    }
    put32(output + offset, crc32(output, offset));
    return true;
}

bool CZ1OperationMemoryBank::decode(const std::uint8_t* input,
                                    std::size_t length) noexcept {
    if (input == nullptr || length != SerializedSize) return false;
    for (unsigned i = 0; i < 4u; ++i)
        if (input[i] != Magic[i]) return false;
    if (get16(input + 4u) != Version ||
        input[6] >= SlotCount || input[7] != 0u) return false;

    const std::size_t checksumOffset = SerializedSize - ChecksumBytes;
    if (get32(input + checksumOffset) != crc32(input, checksumOffset))
        return false;

    CZ1OperationMemoryBank candidate;
    candidate.selectedSlot_ = input[6];
    std::size_t offset = HeaderBytes;
    for (std::size_t slot = 0; slot < SlotCount; ++slot) {
        const std::uint8_t present = input[offset++];
        if (present > 1u) return false;
        if (present != 0u) {
            candidate.valid_[slot] = true;
            for (std::size_t i = 0; i < CZ1OperationMemory::Size; ++i)
                candidate.operations_[slot].raw[i] = input[offset++];
            if (!candidate.operations_[slot].valid()) return false;
        } else {
            for (std::size_t i = 0; i < CZ1OperationMemory::Size; ++i)
                if (input[offset++] != 0u) return false;
        }
    }
    *this = candidate;
    return true;
}

} // namespace minicz
