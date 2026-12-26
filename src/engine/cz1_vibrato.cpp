/* SPDX-License-Identifier: GPL-3.0-only */
#include "minicz/cz1_vibrato.h"

namespace minicz {
namespace {
bool validParameter(CZ1VibratoParameter parameter) noexcept {
    return parameter == CZ1VibratoParameter::Delay ||
           parameter == CZ1VibratoParameter::Rate ||
           parameter == CZ1VibratoParameter::Depth;
}

std::uint16_t encode(CZ1VibratoParameter parameter, std::uint8_t value) noexcept {
    const unsigned n = value;
    // Casio's 0..99 panel values are quantized into progressively coarser
    // machine-value bands. 'group' selects the band and 'step' its resolution;
    // these are encoded 16-bit values, not direct MIDI or percentage values.
    const unsigned group = n < 32u ? 0u : (n - 16u) / 16u;
    const unsigned step = 1u << group;

    if (parameter == CZ1VibratoParameter::Rate) {
        static constexpr std::uint16_t start[6] = {
            0x0020u, 0x0460u, 0x08E0u, 0x11E0u, 0x23E0u, 0x47E0u
        };
        return static_cast<std::uint16_t>(
            start[group] + 32u * step * (n - (group ? 16u + 16u * group : 0u)));
    }

    const unsigned base = group
        ? (n - 16u - 16u * group) * step + ((17u << group) - 1u)
        : n;
    if (parameter == CZ1VibratoParameter::Depth)
        return static_cast<std::uint16_t>(n == 99u ? 0x0300u : base + step);
    return static_cast<std::uint16_t>(base);
}
} // namespace

bool CZ1VibratoValueCodec::humanToMachine(CZ1VibratoParameter parameter,
                                           std::uint8_t human,
                                           std::uint16_t& machine) noexcept {
    if (!validParameter(parameter) || human > MaximumHumanValue)
        return false;
    machine = encode(parameter, human);
    return true;
}

bool CZ1VibratoValueCodec::machineToHuman(CZ1VibratoParameter parameter,
                                           std::uint16_t machine,
                                           std::uint8_t& human) noexcept {
    if (!validParameter(parameter))
        return false;
    // The mapping is quantized and has endpoint exceptions, so algebraically
    // inverting the encoder is error-prone. Search the small bounded human
    // domain instead; this also rejects machine values that are not encodings.
    for (unsigned candidate = 0u; candidate <= MaximumHumanValue; ++candidate) {
        if (encode(parameter, static_cast<std::uint8_t>(candidate)) == machine) {
            human = static_cast<std::uint8_t>(candidate);
            return true;
        }
    }
    return false;
}

} // namespace minicz
