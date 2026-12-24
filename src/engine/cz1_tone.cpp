#include "minicz/cz1_tone.h"

namespace minicz {

bool CZ1NibbleCodec::encode(const std::uint8_t* input, std::size_t inputSize,
                            std::uint8_t* output, std::size_t outputCapacity) noexcept {
    if ((!input && inputSize != 0u) || (!output && inputSize != 0u) ||
        outputCapacity < encodedSize(inputSize)) return false;
    for (std::size_t i = 0; i < inputSize; ++i) {
        output[2u * i] = static_cast<std::uint8_t>(input[i] & 0x0Fu);
        output[2u * i + 1u] = static_cast<std::uint8_t>((input[i] >> 4u) & 0x0Fu);
    }
    return true;
}

bool CZ1NibbleCodec::decode(const std::uint8_t* input, std::size_t inputSize,
                            std::uint8_t* output, std::size_t outputCapacity) noexcept {
    if ((inputSize & 1u) != 0u || (!input && inputSize != 0u) ||
        (!output && inputSize != 0u) || outputCapacity < inputSize / 2u) return false;
    for (std::size_t i = 0; i < inputSize; i += 2u) {
        if (input[i] > 0x0Fu || input[i + 1u] > 0x0Fu) return false;
        output[i / 2u] = static_cast<std::uint8_t>(input[i] | (input[i + 1u] << 4u));
    }
    return true;
}

} // namespace minicz
