#include "minicz/tone_bank.h"

namespace minicz {
namespace {
constexpr std::uint8_t Magic[4] = {'M', 'C', 'Z', 'B'};
constexpr std::uint16_t Version = 2u;
constexpr std::uint16_t LegacyVersion = 1u;

void put16(std::uint8_t* p, std::uint16_t v) noexcept {
    p[0] = static_cast<std::uint8_t>(v & 0xFFu);
    p[1] = static_cast<std::uint8_t>(v >> 8u);
}
std::uint16_t get16(const std::uint8_t* p) noexcept {
    return static_cast<std::uint16_t>(p[0] |
        (static_cast<std::uint16_t>(p[1]) << 8u));
}
void put32(std::uint8_t* p, std::uint32_t v) noexcept {
    for (unsigned i = 0; i < 4u; ++i)
        p[i] = static_cast<std::uint8_t>(v >> (8u * i));
}
std::uint32_t get32(const std::uint8_t* p) noexcept {
    std::uint32_t v = 0;
    for (unsigned i = 0; i < 4u; ++i)
        v |= static_cast<std::uint32_t>(p[i]) << (8u * i);
    return v;
}
} // namespace

bool CZ1ToneBank::set(std::uint8_t program, const CZ1Tone& tone) noexcept {
    if (program >= ProgramCount || !tone.validNative()) return false;
    tones_[program] = tone;
    valid_[program] = true;
    return true;
}

bool CZ1ToneBank::clear(std::uint8_t program) noexcept {
    if (program >= ProgramCount) return false;
    tones_[program] = CZ1Tone{};
    valid_[program] = false;
    return true;
}

bool CZ1ToneBank::has(std::uint8_t program) const noexcept {
    return program < ProgramCount && valid_[program];
}

bool CZ1ToneBank::get(std::uint8_t program, CZ1Tone& tone) const noexcept {
    if (!has(program)) return false;
    tone = tones_[program];
    return true;
}

void CZ1ToneBank::setSelectedProgram(std::uint8_t program) noexcept {
    if (program < ProgramCount) selectedProgram_ = program;
}

std::uint32_t CZ1ToneBank::crc32(const std::uint8_t* data,
                                 std::size_t length) noexcept {
    std::uint32_t crc = 0xFFFFFFFFu;
    for (std::size_t i = 0; i < length; ++i) {
        crc ^= data[i];
        for (unsigned bit = 0; bit < 8u; ++bit)
            crc = (crc >> 1u) ^ (0xEDB88320u &
                (0u - (crc & 1u)));
    }
    return ~crc;
}

bool CZ1ToneBank::encode(std::uint8_t* output,
                         std::size_t capacity) const noexcept {
    if (output == nullptr || capacity < SerializedSize) return false;
    for (unsigned i = 0; i < 4u; ++i) output[i] = Magic[i];
    put16(output + 4u, Version);
    output[6] = selectedProgram_;
    output[7] = 0u;
    std::size_t offset = HeaderBytes;
    for (std::size_t slot = 0; slot < ProgramCount; ++slot) {
        output[offset++] = valid_[slot] ? 1u : 0u;
        for (std::size_t i = 0; i < CZ1Tone::Size; ++i)
            output[offset++] = valid_[slot] ? tones_[slot].raw[i] : 0u;
    }
    put32(output + offset, crc32(output, offset));
    return true;
}

bool CZ1ToneBank::decode(const std::uint8_t* input,
                         std::size_t length) noexcept {
    if (input == nullptr || length != SerializedSize) return false;
    for (unsigned i = 0; i < 4u; ++i)
        if (input[i] != Magic[i]) return false;
    const std::uint16_t version = get16(input + 4u);
    if (version == LegacyVersion) {
        if (get16(input + 6u) != ProgramCount) return false;
    } else if (version == Version) {
        if (input[6] >= ProgramCount || input[7] != 0u) return false;
    } else {
        return false;
    }
    const std::size_t checksumOffset = SerializedSize - ChecksumBytes;
    if (get32(input + checksumOffset) != crc32(input, checksumOffset))
        return false;

    CZ1ToneBank candidate;
    if (version == Version) candidate.selectedProgram_ = input[6];
    std::size_t offset = HeaderBytes;
    for (std::size_t slot = 0; slot < ProgramCount; ++slot) {
        const std::uint8_t present = input[offset++];
        if (present > 1u) return false;
        if (present != 0u) {
            candidate.valid_[slot] = true;
            for (std::size_t i = 0; i < CZ1Tone::Size; ++i)
                candidate.tones_[slot].raw[i] = input[offset++];
            if (!candidate.tones_[slot].validNative()) return false;
        } else {
            for (std::size_t i = 0; i < CZ1Tone::Size; ++i)
                if (input[offset++] != 0u) return false;
        }
    }
    *this = candidate;
    return true;
}

} // namespace minicz
