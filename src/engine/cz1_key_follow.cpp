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
    // Native DCA rate key-follow is exponential: coefficient 95 doubles the
    // rate per octave above MIDI 60 and halves it per octave below. The
    // coefficient is stored in the tone, not as a panel-facing 0..99 value.
    const float exponent = (static_cast<float>(nativeCoefficient) / 95.0f) *
                           (keyDistance / 12.0f);
    return std::exp2(exponent);
}

float CZ1KeyFollowCodec::dcwScale(std::uint8_t coefficient,
                                  std::uint8_t midiNote) noexcept {
    const float keyDistance = static_cast<float>(static_cast<int>(midiNote) - 36);
    // DCW uses a different linear key-follow law and reference key (36).
    // Do not reuse the DCA rate formula: this scales the distortion amount,
    // and the final clamp prevents a negative phase-distortion control value.
    const float follow = static_cast<float>(coefficient) / 255.0f;
    return std::clamp(1.0f - follow * (keyDistance / 48.0f), 0.0f, 1.0f);
}

} // namespace minicz
