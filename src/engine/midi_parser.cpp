/* SPDX-License-Identifier: GPL-3.0-only */
#include "minicz/midi_parser.h"

namespace minicz {

void MidiParser::reset() noexcept {
    m_runningStatus = 0;
    m_currentStatus = 0;
    m_expectedData = 0;
    m_receivedData = 0;
    m_sysexLength = 0;
    m_sysexActive = false;
    m_sysexOverflow = false;
}

std::uint8_t MidiParser::messageLength(std::uint8_t status) noexcept {
    if (status >= 0x80u && status <= 0xEFu) {
        const std::uint8_t kind = status & 0xF0u;
        return (kind == 0xC0u || kind == 0xD0u) ? 1u : 2u;
    }
    switch (status) {
    case 0xF1u: case 0xF3u: return 1u;
    case 0xF2u: return 2u;
    case 0xF6u: return 0u;
    default: return 0u;
    }
}

void MidiParser::emit(MidiEventType type, EventCallback callback,
                      void* context) noexcept {
    if (!callback) return;
    MidiEvent event{};
    event.type = type;
    event.status = m_currentStatus;
    event.data1 = m_data[0];
    event.data2 = m_data[1];
    event.dataLength = m_receivedData;
    callback(context, event);
}

void MidiParser::feedByte(std::uint8_t byte, EventCallback callback,
                          void* context) noexcept {
    if (byte >= 0xF8u) {
        // F9 and FD are reserved MIDI 1.0 realtime status bytes.
        if (byte == 0xF9u || byte == 0xFDu) return;
        if (callback) {
            MidiEvent event{};
            event.type = MidiEventType::Realtime;
            event.status = byte;
            callback(context, event);
        }
        return;
    }

    if (m_sysexActive) {
        if (byte == 0xF7u) {
            if (!m_sysexOverflow && m_sysexLength < m_sysex.size()) {
                m_sysex[m_sysexLength++] = byte;
                if (callback) {
                    MidiEvent event{};
                    event.type = MidiEventType::SysEx;
                    event.status = 0xF0u;
                    event.sysex = m_sysex.data();
                    event.sysexLength = m_sysexLength;
                    callback(context, event);
                }
            }
            m_sysexActive = false;
            m_sysexOverflow = false;
            m_sysexLength = 0;
            return;
        }
        if ((byte & 0x80u) == 0u) {
            if (!m_sysexOverflow) {
                if (m_sysexLength < m_sysex.size())
                    m_sysex[m_sysexLength++] = byte;
                else
                    m_sysexOverflow = true;
            }
            return;
        }
        // Any non-realtime status other than F7 aborts malformed SysEx.
        m_sysexActive = false;
        m_sysexOverflow = false;
        m_sysexLength = 0;
    }

    if (byte & 0x80u) {
        m_receivedData = 0;
        m_data = {};
        if (byte == 0xF7u) return; // Ignore End Of Exclusive outside SysEx.
        if (byte == 0xF4u || byte == 0xF5u) {
            // Undefined System Common statuses cancel running status but are
            // not delivered as valid MIDI events.
            m_runningStatus = 0;
            m_currentStatus = 0;
            m_expectedData = 0;
            return;
        }
        if (byte == 0xF0u) {
            m_runningStatus = 0;
            m_currentStatus = 0;
            m_expectedData = 0;
            m_sysexActive = true;
            m_sysexLength = 1;
            m_sysexOverflow = false;
            m_sysex[0] = byte;
            return;
        }
        if (byte >= 0x80u && byte <= 0xEFu) {
            m_runningStatus = byte;
            m_currentStatus = byte;
            m_expectedData = messageLength(byte);
            return;
        }
        m_runningStatus = 0;
        m_currentStatus = byte;
        m_expectedData = messageLength(byte);
        if (m_expectedData == 0u) {
            emit(MidiEventType::SystemCommon, callback, context);
            m_currentStatus = 0;
        }
        return;
    }

    if (m_currentStatus == 0u) {
        if (m_runningStatus == 0u) return;
        m_currentStatus = m_runningStatus;
        m_expectedData = messageLength(m_runningStatus);
        m_receivedData = 0;
    }
    if (m_receivedData >= m_expectedData || m_expectedData == 0u) return;
    m_data[m_receivedData++] = byte;
    if (m_receivedData == m_expectedData) {
        const MidiEventType type = m_currentStatus < 0xF0u
            ? MidiEventType::ChannelVoice : MidiEventType::SystemCommon;
        emit(type, callback, context);
        if (m_currentStatus < 0xF0u) {
            m_currentStatus = m_runningStatus;
            m_receivedData = 0;
            m_data = {};
        } else {
            m_currentStatus = 0;
            m_expectedData = 0;
            m_receivedData = 0;
        }
    }
}

} // namespace minicz
