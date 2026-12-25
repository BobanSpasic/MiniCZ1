/* SPDX-License-Identifier: GPL-3.0-only */
#include "minicz/cz1_key_follow.h"

#include <algorithm>
#include <cmath>

namespace minicz {

float CZ1KeyFollowCodec::dcaRateScale(std::uint8_t coefficient,
                                      std::uint8_t midiNote) noexcept {
    // Valid Casio coefficients are 0..95; saturate malformed native bytes
    // rather than allowing an unbounded envelope-rate multiplier.
    const auto nativeCoefficient = std::min<std::uint8_t>(coefficient, 95u);
    const float keyDistance = static_cast<float>(static_cast<int>(midiNote) - 60);
    const float exponent = (static_cast<float>(nativeCoefficient) / 95.0f) *
                           (keyDistance / 12.0f);
    return std::exp2(exponent);
}

float CZ1KeyFollowCodec::dcwScale(std::uint8_t coefficient,
                                  std::uint8_t midiNote) noexcept {
    const float keyDistance = static_cast<float>(static_cast<int>(midiNote) - 36);
    const float follow = static_cast<float>(coefficient) / 255.0f;
    return std::clamp(1.0f - follow * (keyDistance / 48.0f), 0.0f, 1.0f);
}

} // namespace minicz
