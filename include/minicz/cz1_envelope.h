#pragma once

#include "minicz/cz1_tone.h"

#include <array>
#include <cstdint>

namespace minicz {

enum class CZ1EnvelopeDomain : std::uint8_t { DCO = 0, DCW = 1, DCA = 2 };

class CZ1EnvelopeValueCodec {
public:
    static std::uint16_t maximumHumanRate(CZ1EnvelopeDomain domain) noexcept;
    static std::uint16_t maximumHumanLevel(CZ1EnvelopeDomain domain) noexcept;
    static bool humanToMachineRate(CZ1EnvelopeDomain domain, std::uint16_t human,
                                   std::uint8_t& machine) noexcept;
    static bool machineToHumanRate(CZ1EnvelopeDomain domain, std::uint8_t machine,
                                   std::uint16_t& human) noexcept;
    static bool humanToMachineLevel(CZ1EnvelopeDomain domain, std::uint16_t human,
                                    std::uint8_t& machine) noexcept;
    static bool machineToHumanLevel(CZ1EnvelopeDomain domain, std::uint8_t machine,
                                    std::uint16_t& human) noexcept;
};

struct CZ1EnvelopePoint {
    std::uint8_t rawRate = 0;
    std::uint8_t rawLevel = 0;
    float ratePerSample = 0.0f;
    float target = 0.0f;
};

struct CZ1EnvelopeDefinition {
    std::array<CZ1EnvelopePoint, 8> points{};
    std::uint8_t rawEnd = 0;
    std::uint8_t endStage = 0;
    std::int8_t sustainStage = -1;

    static bool decode(const CZ1Tone& tone, std::uint8_t line,
                       CZ1EnvelopeDomain domain, float sampleRate,
                       CZ1EnvelopeDefinition& out) noexcept;
};

class CZ1Envelope {
public:
    void setDefinition(const CZ1EnvelopeDefinition& definition) noexcept;
    void noteOn() noexcept;
    void noteOff() noexcept;
    float process() noexcept;
    float processScaled(float rateScale) noexcept;

    bool active() const noexcept { return m_stage <= m_definition.endStage; }
    std::uint8_t stage() const noexcept { return m_stage; }
    float level() const noexcept { return m_level; }

private:
    CZ1EnvelopeDefinition m_definition{};
    std::uint8_t m_stage = 0;
    float m_level = 0.0f;
    bool m_gate = false;
};

} // namespace minicz
