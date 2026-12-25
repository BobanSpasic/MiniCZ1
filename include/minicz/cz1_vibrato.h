#pragma once

#include <cstdint>

namespace minicz {

enum class CZ1VibratoParameter : std::uint8_t {
    Delay = 0,
    Rate = 1,
    Depth = 2
};

// Casio's panel-value to native machine-value mapping for vibrato delay,
// rate and depth (CZ-1 MIDI specification, pp. 84-85; independently used
// by Melodee's native CZ editor). The raw tone also stores the displayed
// 0..99 value in the byte preceding each 16-bit machine value.
class CZ1VibratoValueCodec {
public:
    static constexpr std::uint8_t MaximumHumanValue = 99u;

    static bool humanToMachine(CZ1VibratoParameter parameter,
                               std::uint8_t human,
                               std::uint16_t& machine) noexcept;
    static bool machineToHuman(CZ1VibratoParameter parameter,
                               std::uint16_t machine,
                               std::uint8_t& human) noexcept;
};

} // namespace minicz
