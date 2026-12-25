#pragma once

#include <cstdint>

namespace minicz {

// Native CZ-1 key-follow conversion. The tone stores both the 0..9 panel
// selector and its corresponding Casio coefficient byte; use the coefficient
// byte for DSP, not the selector.
class CZ1KeyFollowCodec {
public:
    static float dcaRateScale(std::uint8_t coefficient,
                              std::uint8_t midiNote) noexcept;
    static float dcwScale(std::uint8_t coefficient,
                          std::uint8_t midiNote) noexcept;
};

} // namespace minicz
