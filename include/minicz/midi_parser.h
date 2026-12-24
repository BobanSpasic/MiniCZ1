#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace minicz {

enum class MidiEventType : std::uint8_t {
    ChannelVoice,
    SystemCommon,
    Realtime,
    SysEx
};

struct MidiEvent {
    MidiEventType type = MidiEventType::ChannelVoice;
    std::uint8_t status = 0;
    std::uint8_t data1 = 0;
    std::uint8_t data2 = 0;
    std::uint8_t dataLength = 0;
    const std::uint8_t* sysex = nullptr;
    std::size_t sysexLength = 0;
};

class MidiParser {
public:
    using EventCallback = void (*)(void* context, const MidiEvent& event) noexcept;
    static constexpr std::size_t MaxSysExBytes = 4096;

    void reset() noexcept;
    void feedByte(std::uint8_t byte, EventCallback callback,
                  void* context) noexcept;

private:
    void emit(MidiEventType type, EventCallback callback, void* context) noexcept;
    static std::uint8_t messageLength(std::uint8_t status) noexcept;

    std::array<std::uint8_t, 2> m_data{};
    std::array<std::uint8_t, MaxSysExBytes> m_sysex{};
    std::uint8_t m_runningStatus = 0;
    std::uint8_t m_currentStatus = 0;
    std::uint8_t m_expectedData = 0;
    std::uint8_t m_receivedData = 0;
    std::size_t m_sysexLength = 0;
    bool m_sysexActive = false;
    bool m_sysexOverflow = false;
};

} // namespace minicz
