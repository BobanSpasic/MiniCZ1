#include "minicz/envelope.h"
#include "minicz/cz1_tone.h"
#include "minicz/cz1_sysex.h"
#include "minicz/cz1_pd.h"
#include "minicz/cz1_envelope.h"
#include "minicz/cz1_vibrato.h"
#include "minicz/cz1_key_follow.h"
#include "minicz/midi_parser.h"
#include "minicz/pd_oscillator.h"
#include "minicz/voice.h"
#include "minicz/synth.h"
#include "minicz/operation_memory.h"

#include <array>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <utility>

namespace {
struct MidiCapture {
    minicz::MidiEvent events[16]{};
    std::uint8_t sysex[64]{};
    unsigned count = 0;
};
void captureMidi(void* context, const minicz::MidiEvent& event) noexcept {
    auto& capture = *static_cast<MidiCapture*>(context);
    if (capture.count >= 16u) return;
    auto& stored = capture.events[capture.count++];
    stored = event;
    if (event.type == minicz::MidiEventType::SysEx && event.sysexLength <= sizeof(capture.sysex)) {
        for (std::size_t i = 0; i < event.sysexLength; ++i)
            capture.sysex[i] = event.sysex[i];
        stored.sysex = capture.sysex;
    }
}
void require(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(1);
    }
}
}

int main() {
    // Human/machine envelope conversions follow the published CZ-1 integer tables.
    for (unsigned d = 0u; d < 3u; ++d) {
        const auto domain = static_cast<minicz::CZ1EnvelopeDomain>(d);
        for (std::uint16_t human = 0u;
             human <= minicz::CZ1EnvelopeValueCodec::maximumHumanRate(domain); ++human) {
            std::uint8_t machine = 0u;
            std::uint16_t roundTrip = 0u;
            require(minicz::CZ1EnvelopeValueCodec::humanToMachineRate(domain, human, machine) &&
                    minicz::CZ1EnvelopeValueCodec::machineToHumanRate(domain, machine, roundTrip) &&
                    roundTrip == human, "CZ envelope rate conversion round-trips every human value");
        }
        for (std::uint16_t human = 0u;
             human <= minicz::CZ1EnvelopeValueCodec::maximumHumanLevel(domain); ++human) {
            std::uint8_t machine = 0u;
            std::uint16_t roundTrip = 0u;
            require(minicz::CZ1EnvelopeValueCodec::humanToMachineLevel(domain, human, machine) &&
                    minicz::CZ1EnvelopeValueCodec::machineToHumanLevel(domain, machine, roundTrip) &&
                    roundTrip == human, "CZ envelope level conversion round-trips every human value");
        }
    }
    std::uint8_t encodedRate = 0u;
    require(minicz::CZ1EnvelopeValueCodec::humanToMachineRate(
                minicz::CZ1EnvelopeDomain::DCA, 106u, encodedRate) && encodedRate == 127u,
            "DCA rate exposes the documented extended human maximum");
    require(!minicz::CZ1EnvelopeValueCodec::humanToMachineRate(
                minicz::CZ1EnvelopeDomain::DCO, 100u, encodedRate),
            "DCO rate rejects values above its documented human maximum");
    std::uint16_t decodedHuman = 0u;
    require(!minicz::CZ1EnvelopeValueCodec::machineToHumanLevel(
                minicz::CZ1EnvelopeDomain::DCO, 64u, decodedHuman),
            "DCO level conversion identifies the four unused machine codes");
    require(!minicz::CZ1EnvelopeValueCodec::machineToHumanRate(
                minicz::CZ1EnvelopeDomain::DCW, 7u, decodedHuman),
            "DCW rate conversion rejects machine values below its documented base");
    require(!minicz::CZ1EnvelopeValueCodec::machineToHumanLevel(
                minicz::CZ1EnvelopeDomain::DCA, 28u, decodedHuman),
            "DCA level conversion identifies its unused machine-value gap");

    minicz::CZ1Tone lineCopyTone{};
    for (unsigned i = 0u; i < 57u; ++i) {
        lineCopyTone.raw[14u + i] = static_cast<std::uint8_t>(i + 1u);
        lineCopyTone.raw[71u + i] = static_cast<std::uint8_t>(200u - i);
    }
    lineCopyTone.raw[15] = static_cast<std::uint8_t>((lineCopyTone.raw[15] & 0xC3u) | 0x2Cu);
    const std::uint8_t globalModulation = lineCopyTone.raw[15] & 0x3Cu;
    require(minicz::copyCZ1ToneLine(lineCopyTone, 0u, 1u),
            "CZ line copy accepts LINE 1 to LINE 2");
    require(std::equal(lineCopyTone.raw.begin() + 14, lineCopyTone.raw.begin() + 71,
                       lineCopyTone.raw.begin() + 71),
            "CZ line copy duplicates all 57 native bytes");
    require(minicz::copyCZ1ToneLine(lineCopyTone, 1u, 0u) &&
            (lineCopyTone.raw[15] & 0x3Cu) == globalModulation,
            "CZ LINE 2 to LINE 1 copy preserves global modulation/output bits");
    require(!minicz::copyCZ1ToneLine(lineCopyTone, 0u, 0u) &&
            !minicz::copyCZ1ToneLine(lineCopyTone, 2u, 0u),
            "CZ line copy rejects identical or invalid line indices");

    require(std::fabs(minicz::CZ1KeyFollowCodec::dcaRateScale(0u, 72u) - 1.0f) < 1.0e-6f &&
            std::fabs(minicz::CZ1KeyFollowCodec::dcaRateScale(95u, 60u) - 1.0f) < 1.0e-6f &&
            std::fabs(minicz::CZ1KeyFollowCodec::dcaRateScale(95u, 72u) - 2.0f) < 1.0e-6f &&
            std::fabs(minicz::CZ1KeyFollowCodec::dcaRateScale(95u, 48u) - 0.5f) < 1.0e-6f,
            "CZ DCA key follow uses the native exponential coefficient curve");
    require(std::fabs(minicz::CZ1KeyFollowCodec::dcaRateScale(255u, 72u) - 2.0f) < 1.0e-6f,
            "CZ DCA key-follow conversion bounds malformed coefficients to the native maximum");
    require(std::fabs(minicz::CZ1KeyFollowCodec::dcwScale(255u, 36u) - 1.0f) < 1.0e-6f &&
            std::fabs(minicz::CZ1KeyFollowCodec::dcwScale(255u, 60u) - 0.5f) < 1.0e-6f &&
            std::fabs(minicz::CZ1KeyFollowCodec::dcwScale(255u, 84u)) < 1.0e-6f &&
            std::fabs(minicz::CZ1KeyFollowCodec::dcwScale(255u, 24u) - 1.0f) < 1.0e-6f,
            "CZ DCW key follow uses the native linear coefficient curve and clamps at zero");

    // Casio's native vibrato display values map non-linearly to 16-bit machine values.
    for (std::uint8_t parameter = 0u; parameter < 3u; ++parameter) {
        const auto kind = static_cast<minicz::CZ1VibratoParameter>(parameter);
        for (unsigned human = 0u; human <= 99u; ++human) {
            std::uint16_t machine = 0u;
            std::uint8_t roundTrip = 0u;
            require(minicz::CZ1VibratoValueCodec::humanToMachine(
                        kind, static_cast<std::uint8_t>(human), machine) &&
                    minicz::CZ1VibratoValueCodec::machineToHuman(kind, machine, roundTrip) &&
                    roundTrip == human,
                    "CZ vibrato delay/rate/depth conversions round-trip every panel value");
        }
    }
    std::uint16_t vibratoMachine = 0u;
    require(minicz::CZ1VibratoValueCodec::humanToMachine(
                minicz::CZ1VibratoParameter::Rate, 50u, vibratoMachine) &&
            vibratoMachine == 0x09E0u,
            "CZ vibrato rate 50 matches the published native machine value");
    require(minicz::CZ1VibratoValueCodec::humanToMachine(
                minicz::CZ1VibratoParameter::Depth, 99u, vibratoMachine) &&
            vibratoMachine == 0x0300u,
            "CZ vibrato depth 99 matches the native maximum encoding");
    std::uint16_t unusedVibratoMachine = 0u;
    require(!minicz::CZ1VibratoValueCodec::humanToMachine(
                minicz::CZ1VibratoParameter::Rate, 100u, unusedVibratoMachine),
            "CZ vibrato conversion rejects panel values above 99");
    std::uint8_t vibratoHuman = 0u;
    require(!minicz::CZ1VibratoValueCodec::machineToHuman(
                minicz::CZ1VibratoParameter::Depth, 0xFFFFu, vibratoHuman),
            "CZ vibrato conversion rejects unknown machine values");

    // Native CZ-1 operation-memory payloads and the separate MiniCZ1 bank container.
    for (std::uint8_t mode = 0u; mode < 3u; ++mode) {
        minicz::CZ1OperationMemory operation{};
        operation.raw[0] = mode;
        operation.raw[1] = 50u; operation.raw[2] = 0u; operation.raw[3] = 50u;
        operation.raw[4] = 0u; operation.raw[5] = 0u; operation.raw[6] = 3u;
        operation.raw[7] = 50u; operation.raw[8] = 1u;
        if (mode == 0u) {
            operation.raw[9] = 0u; operation.raw[10] = 0u; operation.raw[11] = 60u;
        } else if (mode == 1u) {
            operation.raw[9] = 1u; operation.raw[10] = 1u;
            operation.raw[11] = 0u; operation.raw[12] = 1u;
            operation.raw[13] = 8u; operation.raw[14] = 12u;
            operation.raw[15] = 0x11u; operation.raw[16] = 0x05u;
        } else {
            operation.raw[9] = 24u; operation.raw[10] = 2u;
            operation.raw[11] = 36u; operation.raw[12] = 2u;
            operation.raw[13] = 24u; operation.raw[14] = 0u;
            operation.raw[15] = 1u; operation.raw[16] = 8u;
            operation.raw[17] = 12u; operation.raw[18] = 0x81u;
            operation.raw[19] = 0x82u;
        }
        require(operation.valid(), "native operation-memory fixture is valid for each mode");
        std::array<std::uint8_t, minicz::CZ1OperationMemory::EncodedDataBytes> operationData{};
        require(operation.encodeData(operationData.data(), operationData.size()),
                "encode native operation-memory data as MIDI-safe nibbles");
        minicz::CZ1OperationMemory decodedOperation{};
        require(decodedOperation.decodeData(operationData.data(), operationData.size()) &&
                decodedOperation.raw == operation.raw,
                "operation-memory payload round-trips losslessly for all three modes");
        auto malformedOperationData = operationData;
        malformedOperationData[3] = 0x10u;
        require(!decodedOperation.decodeData(malformedOperationData.data(), malformedOperationData.size()) &&
                decodedOperation.raw == operation.raw,
                "malformed operation-memory payload is rejected transactionally");
    }

    minicz::CZ1OperationMemoryBank operationBank{};
    minicz::CZ1OperationMemory normalOperation{};
    normalOperation.raw[0] = 0u; normalOperation.raw[1] = 50u;
    normalOperation.raw[3] = 50u; normalOperation.raw[6] = 3u;
    normalOperation.raw[7] = 50u; normalOperation.raw[8] = 1u;
    normalOperation.raw[11] = 60u;
    require(operationBank.set(0u, normalOperation) && operationBank.has(0u),
            "operation-memory bank stores a valid slot");
    operationBank.setSelectedSlot(0u);
    std::array<std::uint8_t, minicz::CZ1OperationMemoryBank::SerializedSize> operationBankBytes{};
    require(operationBank.encode(operationBankBytes.data(), operationBankBytes.size()),
            "serialize CRC-protected operation-memory bank");
    minicz::CZ1OperationMemoryBank restoredOperationBank{};
    require(restoredOperationBank.decode(operationBankBytes.data(), operationBankBytes.size()) &&
            restoredOperationBank.has(0u) && restoredOperationBank.selectedSlot() == 0u,
            "restore operation-memory slot and selected-slot metadata");
    minicz::CZ1OperationMemory restoredOperation{};
    require(restoredOperationBank.get(0u, restoredOperation) &&
            restoredOperation.raw == normalOperation.raw,
            "restored operation-memory record is byte-exact");
    auto corruptOperationBank = operationBankBytes;
    corruptOperationBank[20] ^= 0x01u;
    require(!restoredOperationBank.decode(corruptOperationBank.data(), corruptOperationBank.size()) &&
            restoredOperationBank.get(0u, restoredOperation) &&
            restoredOperation.raw == normalOperation.raw,
            "CRC failure leaves the previously loaded operation-memory bank unchanged");

    // Exercise every operation-memory slot, including the final slot and clear semantics.
    minicz::CZ1OperationMemoryBank completeOperationBank{};
    std::array<minicz::CZ1OperationMemory, minicz::CZ1OperationMemoryBank::SlotCount> completeOperationExpected{};
    for (std::uint8_t slot = 0u; slot < minicz::CZ1OperationMemoryBank::SlotCount; ++slot) {
        minicz::CZ1OperationMemory operation{};
        operation.raw[0] = static_cast<std::uint8_t>(slot % 3u);
        operation.raw[1] = 50u; operation.raw[3] = 50u;
        operation.raw[6] = 3u; operation.raw[7] = 50u; operation.raw[8] = 1u;
        if (operation.raw[0] == 0u) {
            operation.raw[11] = 60u;
        } else if (operation.raw[0] == 1u) {
            operation.raw[10] = 1u; operation.raw[12] = 1u;
            operation.raw[13] = 8u; operation.raw[14] = 12u;
            operation.raw[15] = 0x11u; operation.raw[16] = 5u;
        } else {
            operation.raw[9] = 24u; operation.raw[10] = 2u;
            operation.raw[11] = 36u; operation.raw[12] = 2u;
            operation.raw[13] = 24u; operation.raw[15] = 1u;
            operation.raw[16] = 8u; operation.raw[17] = 12u;
            operation.raw[18] = 0x81u; operation.raw[19] = 0x82u;
        }
        completeOperationExpected[slot] = operation;
        require(completeOperationBank.set(slot, operation),
                "store every valid operation-memory slot");
    }
    completeOperationBank.setSelectedSlot(63u);
    require(!completeOperationBank.set(64u, normalOperation) &&
            !completeOperationBank.has(64u) &&
            !completeOperationBank.get(64u, restoredOperation),
            "reject operation-memory slot index beyond 63");
    std::array<std::uint8_t, minicz::CZ1OperationMemoryBank::SerializedSize> completeBankBytes{};
    require(completeOperationBank.encode(completeBankBytes.data(), completeBankBytes.size()),
            "serialize all 64 operation-memory slots");
    minicz::CZ1OperationMemoryBank completeBankRestored{};
    require(completeBankRestored.decode(completeBankBytes.data(), completeBankBytes.size()) &&
            completeBankRestored.selectedSlot() == 63u,
            "restore selected operation-memory slot 64");
    for (std::uint8_t slot = 0u; slot < minicz::CZ1OperationMemoryBank::SlotCount; ++slot) {
        minicz::CZ1OperationMemory actual{};
        require(completeBankRestored.get(slot, actual) &&
                actual.raw == completeOperationExpected[slot].raw,
                "restore every populated operation-memory slot byte-exactly");
    }
    require(completeBankRestored.clear(63u) && !completeBankRestored.has(63u) &&
            !completeBankRestored.clear(64u),
            "clear operation-memory slot and reject out-of-range clear");
    require(completeBankRestored.set(63u, normalOperation),
            "reuse cleared operation-memory slot");

    // MIDI sustain pedal defers note release until CC64 is lifted.
    minicz::Synth sustainSynth;
    sustainSynth.setSampleRate(8000.0f);
    sustainSynth.noteOn(60u, 100u);
    sustainSynth.setSustainPedal(true);
    sustainSynth.noteOff(60u);
    for (unsigned i = 0; i < 80000u; ++i) (void)sustainSynth.process();
    require(sustainSynth.activeVoiceCount() == 1u,
            "sustain pedal must hold a released key's voice");
    sustainSynth.setSustainPedal(false);
    for (unsigned i = 0; i < 80000u; ++i) (void)sustainSynth.process();
    require(sustainSynth.activeVoiceCount() == 0u,
            "lifting sustain pedal must release deferred notes");

    minicz::Synth allNotesSynth;
    allNotesSynth.setSampleRate(8000.0f);
    allNotesSynth.noteOn(64u, 100u);
    allNotesSynth.setSustainPedal(true);
    allNotesSynth.allNotesOff();
    for (unsigned i = 0; i < 80000u; ++i) (void)allNotesSynth.process();
    require(allNotesSynth.activeVoiceCount() == 1u,
            "all-notes-off must honor an active sustain pedal");
    allNotesSynth.panic();
    require(allNotesSynth.activeVoiceCount() == 0u,
            "panic must immediately silence sustained voices");

    // Casio low-nibble-first known vector: logical 0xA4 -> 0x04, 0x0A.
    const std::uint8_t knownIn[] = {0xA4, 0x12, 0x5C, 0x08};
    std::uint8_t knownEncoded[8]{};
    require(minicz::CZ1NibbleCodec::encode(knownIn, 4, knownEncoded, sizeof(knownEncoded)),
            "CZ nibble encoder should accept valid input");
    const std::uint8_t expected[] = {0x04,0x0A, 0x02,0x01, 0x0C,0x05, 0x08,0x00};
    for (unsigned i = 0; i < 8; ++i)
        require(knownEncoded[i] == expected[i], "CZ nibble order must be low nibble first");
    std::uint8_t knownDecoded[4]{};
    require(minicz::CZ1NibbleCodec::decode(knownEncoded, sizeof(knownEncoded),
            knownDecoded, sizeof(knownDecoded)), "CZ nibble decoder should accept valid input");
    for (unsigned i = 0; i < 4; ++i)
        require(knownDecoded[i] == knownIn[i], "CZ nibble codec must round-trip bytes");
    const std::uint8_t invalidNibble[] = {0x10, 0x00};
    require(!minicz::CZ1NibbleCodec::decode(invalidNibble, sizeof(invalidNibble),
            knownDecoded, sizeof(knownDecoded)), "CZ decoder must reject non-nibble MIDI data");
    require(!minicz::CZ1NibbleCodec::decode(expected, 7, knownDecoded, sizeof(knownDecoded)),
            "CZ decoder must reject odd payload lengths");

    // Kasploosh's published example: Sine-Pulse + Pulse, DoubleSaw window,
    // Ring-1 modulation, normal (non-special) output.
    const std::uint8_t hiddenBytes[] = {0x0B, 0x08, 0x00, 0x06};
    minicz::CZ1WaveConfig hidden{};
    require(minicz::decodeCZ1WaveConfig(hiddenBytes, hidden),
            "CZ waveform control must decode directly from four SysEx nibbles");
    require(hidden.raw == 0x8B60u, "CZ waveform control word byte order");
    require(hidden.line1 == minicz::CZ1Wave::SinePulse, "hidden wave 1 code");
    require(hidden.line2 == minicz::CZ1Wave::Pulse, "hidden wave 2 code");
    require(hidden.line2Enabled, "second line enable bit");
    require(hidden.window == minicz::CZ1Window::DoubleSaw, "DoubleSaw window code");
    require(hidden.modulation == minicz::CZ1Modulation::Ring1, "Ring-1 modulation code");
    require(!hidden.specialModulationOutput, "normal modulation output bit");
    const auto special = minicz::CZ1WaveConfig::decode(0x8B64u);
    require(special.specialModulationOutput, "special mode must be independently decoded");
    require(special.reserved == 0u, "reserved bits retained");
    const auto aliases = minicz::CZ1WaveConfig::decode(0x8D80u);
    require(aliases.window == minicz::CZ1Window::DoubleSawAlias6,
            "window alias code must not be discarded");


    // Complete CZ-1 direct 0x30 tone dump frames (legacy and native payloads).
    std::array<std::uint8_t, minicz::CZ1Tone::Size> toneBytes{};
    for (std::size_t i = 0; i < toneBytes.size(); ++i)
        toneBytes[i] = static_cast<std::uint8_t>((i * 37u + 11u) & 0xFFu);
    // Keep the synthetic native frame within the CZ-1 machine-value ranges.
    toneBytes[0] = 0u; toneBytes[1] = 0u; toneBytes[2] &= 0xFCu; toneBytes[3] %= 48u;
    for (const std::size_t off : {std::size_t{0}, std::size_t{57}}) {
        toneBytes[16u + off] = 0xE9u;
        toneBytes[18u + off] = 9u;
    }
    for (const std::size_t end : {std::size_t{20}, std::size_t{37}, std::size_t{54},
                                  std::size_t{77}, std::size_t{94}, std::size_t{111}})
        toneBytes[end] &= 0xF7u;
    minicz::CZ1Tone validTone{};
    validTone.raw = toneBytes;
    require(validTone.validNative(), "valid native CZ-1 fixture passes machine-value validation");

    auto renderWave2Enable = [](bool enabled, bool line2) {
        minicz::CZ1Tone tone{};
        tone.raw[0] = line2 ? 1u : 0u; // Select physical LINE 1 or LINE 2 only.
        const unsigned control = line2 ? 71u : 14u;
        tone.raw[control] = enabled ? 0x0Au : 0x08u; // WAVE 1=SAW, WAVE 2=PULSE; bit 9 enables WAVE 2.
        tone.raw[control + 1u] = 0u;
        const unsigned offset = line2 ? 57u : 0u;
        tone.raw[54u + offset] = 1u; tone.raw[55u + offset] = 0x7Fu; tone.raw[56u + offset] = 0x80u;
        tone.raw[37u + offset] = 1u; tone.raw[38u + offset] = 0x7Fu; tone.raw[39u + offset] = 0x7Fu;
        tone.raw[20u + offset] = 1u; tone.raw[21u + offset] = 0x7Fu; tone.raw[22u + offset] = 0xFFu;
        tone.raw[23u + offset] = 0x7Fu; tone.raw[24u + offset] = 0u;
        minicz::Voice voice;
        voice.setSampleRate(48000.0f);
        require(voice.setTone(tone), "native paired-wave tone loads");
        voice.noteOn(60u, 1.0f);
        std::array<float, 256> output{};
        for (auto& sample : output) sample = voice.process();
        return output;
    };
    for (const bool line2 : {false, true}) {
        const auto wave2Disabled = renderWave2Enable(false, line2);
        const auto wave2Enabled = renderWave2Enable(true, line2);
        float wave2Difference = 0.0f;
        for (std::size_t i = 0; i < wave2Enabled.size(); ++i)
            wave2Difference += std::fabs(wave2Enabled[i] - wave2Disabled[i]);
        require(wave2Difference > 0.01f,
                "native tone renderer honors each physical line's second-wave enable bit");
    }

    minicz::CZ1Tone pitchTone{};
    pitchTone.raw[0] = 0u;
    pitchTone.raw[4] = 0x04u;
    pitchTone.raw[9] = 0x00u;
    pitchTone.raw[10] = 0x20u;
    pitchTone.raw[13] = 0x01u;
    pitchTone.raw[54] = 1u; pitchTone.raw[55] = 0x7Fu; pitchTone.raw[56] = 0x80u;
    pitchTone.raw[37] = 1u; pitchTone.raw[38] = 0x7Fu; pitchTone.raw[39] = 0xFFu;
    pitchTone.raw[20] = 1u; pitchTone.raw[21] = 0x7Fu; pitchTone.raw[22] = 0xFFu;
    pitchTone.raw[23] = 0x7Fu; pitchTone.raw[24] = 0u;
    minicz::Voice pitchBaseVoice;
    minicz::Voice pitchShiftedVoice;
    pitchBaseVoice.setSampleRate(8000.0f);
    pitchShiftedVoice.setSampleRate(8000.0f);
    require(pitchBaseVoice.setTone(pitchTone) && pitchShiftedVoice.setTone(pitchTone),
            "performance pitch fixture loads the same native tone");
    pitchShiftedVoice.setPerformancePitchOffset(12.0f);
    pitchBaseVoice.noteOn(60u, 1.0f);
    pitchShiftedVoice.noteOn(60u, 1.0f);
    bool pitchOffsetAudible = false;
    for (unsigned i = 0; i < 256u; ++i) {
        const float base = pitchBaseVoice.process();
        const float shifted = pitchShiftedVoice.process();
        if (std::fabs(base - shifted) > 1.0e-5f) pitchOffsetAudible = true;
    }
    require(pitchOffsetAudible,
            "per-performance pitch offset changes native CZ oscillator frequency");

    minicz::Voice pitchRampVoice;
    minicz::Voice pitchReferenceVoice;
    pitchRampVoice.setSampleRate(8000.0f);
    pitchReferenceVoice.setSampleRate(8000.0f);
    require(pitchRampVoice.setTone(pitchTone) && pitchReferenceVoice.setTone(pitchTone),
            "pitch ramp fixtures load the same native tone");
    pitchRampVoice.noteOn(60u, 1.0f);
    pitchReferenceVoice.noteOn(60u, 1.0f);
    pitchRampVoice.setPitchTransition(12.0f, 800u);
    bool rampAudible = false;
    bool rampRemainsFinite = true;
    for (unsigned i = 0; i < 256u; ++i) {
        const float ramp = pitchRampVoice.process();
        const float reference = pitchReferenceVoice.process();
        rampAudible = rampAudible || std::fabs(ramp - reference) > 1.0e-6f;
        rampRemainsFinite = rampRemainsFinite && std::isfinite(ramp);
    }
    require(rampAudible, "pitch transition audibly departs from the target pitch");
    for (unsigned i = 0; i < 544u; ++i)
        rampRemainsFinite = rampRemainsFinite && std::isfinite(pitchRampVoice.process());
    require(rampRemainsFinite, "pitch transition remains finite through its complete ramp");
    minicz::Synth effectModeSynth;
    effectModeSynth.setPitchEffects(true, 30u, true, true, -6, 15u);
    // CZ-1 disallows portamento and glide at the same time; the API enforces
    // portamento priority and leaves glide inactive in this combination.
    effectModeSynth.setSampleRate(8000.0f);
    require(effectModeSynth.storeProgramTone(0u, validTone),
            "pitch-effect fixture stores a valid tone");
    effectModeSynth.selectProgram(0u);
    effectModeSynth.noteOn(60u, 100u);
    effectModeSynth.noteOn(67u, 100u);
    for (unsigned i = 0; i < 64u; ++i)
        require(std::isfinite(effectModeSynth.process()),
                "portamento-enabled synth output remains finite");

    minicz::Synth bankSynth;
    require(bankSynth.storeProgramTone(0u, validTone),
            "tone bank accepts a valid native tone in program zero");
    auto alternateTone = validTone;
    alternateTone.raw[128] = 'B';
    require(bankSynth.storeProgramTone(5u, alternateTone),
            "tone bank accepts a valid native tone in another program");
    require(bankSynth.hasProgram(0u) && bankSynth.hasProgram(5u) &&
            !bankSynth.hasProgram(1u), "tone bank tracks populated program slots");
    require(bankSynth.selectProgram(5u) && bankSynth.currentProgram() == 5u,
            "program selection loads the requested tone slot");

    require(bankSynth.setSecondaryTone(validTone),
            "performance engine accepts a valid second tone");
    require(bankSynth.setPerformance(minicz::CZ1PerformanceMode::ToneMix,
            60u, 12u, 9u, true, true),
            "configure CZ-1 Tone Mix performance mode");
    bankSynth.noteOn(60u, 100u);
    require(bankSynth.activeVoiceCount() == 2u,
            "Tone Mix allocates one voice on each CZ-1 sound engine");
    bankSynth.panic();
    for (std::uint8_t note = 60u; note < 65u; ++note)
        bankSynth.noteOn(note, 100u);
    require(bankSynth.activeVoiceCount() == 8u,
            "Tone Mix enforces the CZ-1 four-note polyphony limit across two engines");
    bankSynth.panic();
    require(bankSynth.setPerformance(minicz::CZ1PerformanceMode::KeySplit,
            24u, 15u, 10u, true, true),
            "configure CZ-1 Key Split performance mode");
    bankSynth.noteOn(47u, 100u);
    bankSynth.noteOn(48u, 100u);
    require(bankSynth.activeVoiceCount() == 2u,
            "Key Split routes notes on either side of the CZ-1 split key to separate engines");
    bankSynth.panic();
    require(bankSynth.setPerformance(minicz::CZ1PerformanceMode::KeySplit,
            24u, 15u, 10u, true, false),
            "configure a Key Split with upper tone disabled");
    bankSynth.noteOn(48u, 100u);
    require(bankSynth.activeVoiceCount() == 0u,
            "disabled Key Split zone does not allocate voices");
    require(!bankSynth.setPerformance(minicz::CZ1PerformanceMode::ToneMix,
            60u, 0u, 9u, true, true),
            "reject out-of-range performance tone levels");

    minicz::Synth splitSustainSynth;
    splitSustainSynth.setSampleRate(8000.0f);
    require(splitSustainSynth.setSecondaryTone(validTone),
            "Key Split sustain fixture accepts second tone");
    require(splitSustainSynth.setPerformance(minicz::CZ1PerformanceMode::KeySplit,
            24u, 15u, 15u, true, true),
            "configure Key Split sustain fixture");
    splitSustainSynth.setSplitSustainEnabled(true, false);
    splitSustainSynth.noteOn(47u, 100u); // Last lower key at split point 24.
    splitSustainSynth.noteOn(48u, 100u); // First upper key.
    splitSustainSynth.setSustainPedal(true);
    splitSustainSynth.noteOff(47u);
    splitSustainSynth.noteOff(48u);
    require(splitSustainSynth.deferredVoiceCount() == 1u,
            "Key Split sustain defers LOWER note-off but not disabled UPPER note-off");
    splitSustainSynth.setSustainPedal(false);
    require(splitSustainSynth.deferredVoiceCount() == 0u,
            "pedal-up releases the held Key Split lower zone");
    require(!bankSynth.selectProgram(1u) && bankSynth.currentProgram() == 5u,
            "empty program selection leaves the current tone unchanged");

    auto namedTone = alternateTone;
    const char toneLabel[] = "BRASS TEST";
    for (std::size_t i = 0; i < 16u; ++i) namedTone.raw[128u + i] = ' ';
    for (std::size_t i = 0; i < sizeof(toneLabel) - 1u; ++i)
        namedTone.raw[128u + i] = static_cast<std::uint8_t>(toneLabel[i]);
    bankSynth.setTone(namedTone);
    char displayedName[17]{};
    require(bankSynth.currentToneName(displayedName, sizeof(displayedName)) &&
            std::strcmp(displayedName, toneLabel) == 0,
            "current tone name is available to the hardware display");

    std::array<std::uint8_t, minicz::CZ1ToneBank::SerializedSize> savedBank{};
    require(bankSynth.exportToneBank(savedBank.data(), savedBank.size()),
            "synth exports its program bank");
    minicz::Synth restoredBankSynth;
    require(restoredBankSynth.importToneBank(savedBank.data(), savedBank.size()),
            "synth imports its program bank");
    require(restoredBankSynth.hasProgram(0u) && restoredBankSynth.hasProgram(5u) &&
            restoredBankSynth.currentProgram() == 5u,
            "synth restores tone slots and previously selected program");
    require(restoredBankSynth.selectProgram(5u),
            "restored synth can select another saved tone");

    std::array<std::uint8_t, 288> toneNibbles{};
    require(minicz::CZ1NibbleCodec::encode(toneBytes.data(), toneBytes.size(),
            toneNibbles.data(), toneNibbles.size()), "encode native CZ tone payload");
    std::array<std::uint8_t, 295> directDump{};
    directDump[0] = 0xF0; directDump[1] = 0x44;
    directDump[2] = 0; directDump[3] = 0; directDump[4] = 0x73;
    directDump[5] = 0x30;
    for (std::size_t i = 0; i < toneNibbles.size(); ++i) directDump[6 + i] = toneNibbles[i];
    directDump.back() = 0xF7;
    const auto parsedNative = minicz::CZ1SysEx::parseToneDump(directDump.data(), directDump.size());
    require(parsedNative.valid(), "parse direct native CZ-1 tone dump");
    require(parsedNative.format == minicz::CZ1SysExFormat::Native144, "native CZ-1 dump format");
    require(parsedNative.channel == 3u, "CZ-1 SysEx channel nibble");
    require(parsedNative.slot == 0xFFu, "direct tone dump has no receive slot");
    std::array<std::uint8_t, 296> receiveFrame{};
    std::size_t receiveFrameSize = 0u;
    require(minicz::CZ1SysEx::encodeToneReceiveFrame(validTone, 3u, 12u,
            minicz::CZ1SysExFormat::Native144, receiveFrame.data(),
            receiveFrame.size(), receiveFrameSize) && receiveFrameSize == 296u,
            "encode native CZ receive-request tone frame");
    const auto parsedReceiveFrame = minicz::CZ1SysEx::parseToneDump(
        receiveFrame.data(), receiveFrameSize);
    require(parsedReceiveFrame.valid() && parsedReceiveFrame.slot == 12u &&
            parsedReceiveFrame.format == minicz::CZ1SysExFormat::Native144 &&
            parsedReceiveFrame.tone.raw == validTone.raw,
            "parse native CZ receive-request frame with slot index");
    std::array<std::uint8_t, 264> legacyReceiveFrame{};
    std::size_t legacyReceiveSize = 0u;
    require(minicz::CZ1SysEx::encodeToneReceiveFrame(validTone, 0u, 63u,
            minicz::CZ1SysExFormat::Legacy128, legacyReceiveFrame.data(),
            legacyReceiveFrame.size(), legacyReceiveSize) && legacyReceiveSize == 264u &&
            minicz::CZ1SysEx::parseToneDump(legacyReceiveFrame.data(), legacyReceiveSize).valid(),
            "encode and parse legacy CZ receive-request frame");


    std::array<std::uint8_t, 295> encodedNative{};
    std::size_t encodedNativeSize = 0u;
    require(minicz::CZ1SysEx::encodeToneDump(validTone, 3u,
            minicz::CZ1SysExFormat::Native144, 0x30u,
            encodedNative.data(), encodedNative.size(), encodedNativeSize),
            "encode native CZ-1 direct tone dump");
    require(encodedNativeSize == encodedNative.size() &&
            minicz::CZ1SysEx::parseToneDump(encodedNative.data(), encodedNativeSize).valid(),
            "native CZ-1 SysEx encoder output parses back");
    require(!minicz::CZ1SysEx::encodeToneDump(validTone, 3u,
            minicz::CZ1SysExFormat::Legacy128, 0x21u,
            encodedNative.data(), encodedNative.size(), encodedNativeSize),
            "reject request/control command as a tone payload");
    require(!minicz::CZ1SysEx::encodeToneDump(validTone, 3u,
            static_cast<minicz::CZ1SysExFormat>(0x7Fu), 0x30u,
            encodedNative.data(), encodedNative.size(), encodedNativeSize),
            "reject unknown tone format enum");
    auto invalidNativeDump = directDump;
    invalidNativeDump[7] = 0x0Fu; // raw byte 0 becomes 0xF0: reserved high bits set.
    require(minicz::CZ1SysEx::parseToneDump(invalidNativeDump.data(), invalidNativeDump.size()).status ==
            minicz::CZ1SysExStatus::InvalidTone,
            "reject native CZ tone with out-of-range machine fields");
    for (std::size_t i = 0; i < toneBytes.size(); ++i)
        require(parsedNative.tone.raw[i] == toneBytes[i], "native CZ tone SysEx round trip");


    std::array<minicz::CZ1Tone, 2> toneBank{};
    toneBank[0] = validTone;
    toneBank[1] = validTone;
    toneBank[1].raw[128] = 'B';
    toneBank[1].raw[129] = 'A';
    std::array<std::uint8_t, 590> encodedToneBank{};
    std::size_t encodedToneBankSize = 0u;
    require(minicz::CZ1SysEx::encodeToneBank(toneBank.data(), toneBank.size(), 2u,
            minicz::CZ1SysExFormat::Native144, encodedToneBank.data(),
            encodedToneBank.size(), encodedToneBankSize) && encodedToneBankSize == 590u,
            "encode concatenated native CZ tone bank");
    std::array<minicz::CZ1Tone, 64> decodedToneBank{};
    std::size_t decodedToneCount = 0u;
    require(minicz::CZ1SysEx::parseToneBank(encodedToneBank.data(), encodedToneBankSize,
            decodedToneBank.data(), decodedToneBank.size(), decodedToneCount) &&
            decodedToneCount == 2u &&
            decodedToneBank[0].raw == toneBank[0].raw &&
            decodedToneBank[1].raw == toneBank[1].raw,
            "parse concatenated native CZ tone bank transactionally");
    auto brokenToneBank = encodedToneBank;
    brokenToneBank[300] = 0xF0u;
    decodedToneCount = 99u;
    require(!minicz::CZ1SysEx::parseToneBank(brokenToneBank.data(), encodedToneBankSize,
            decodedToneBank.data(), decodedToneBank.size(), decodedToneCount) &&
            decodedToneCount == 0u,
            "reject malformed frame in concatenated tone bank without partial count");

    std::array<std::uint8_t, 263> legacyDump{};
    legacyDump[0] = 0xF0; legacyDump[1] = 0x44;
    legacyDump[2] = 0; legacyDump[3] = 0; legacyDump[4] = 0x70;
    legacyDump[5] = 0x30;
    std::array<std::uint8_t, 256> legacyNibbles{};
    require(minicz::CZ1NibbleCodec::encode(toneBytes.data(), 128u,
            legacyNibbles.data(), legacyNibbles.size()), "encode legacy CZ tone payload");
    for (std::size_t i = 0; i < legacyNibbles.size(); ++i) legacyDump[6 + i] = legacyNibbles[i];
    legacyDump.back() = 0xF7;
    const auto parsedLegacy = minicz::CZ1SysEx::parseToneDump(legacyDump.data(), legacyDump.size());
    require(parsedLegacy.valid(), "parse legacy 128-byte CZ tone frame");
    require(parsedLegacy.format == minicz::CZ1SysExFormat::Legacy128, "legacy CZ frame format");
    require(parsedLegacy.tone.raw[127] == toneBytes[127], "legacy CZ data retained");
    require(parsedLegacy.tone.raw[128] == static_cast<std::uint8_t>(' '), "legacy tone name padded");

    std::array<std::uint8_t, 263> encodedLegacy{};
    std::size_t encodedLegacySize = 0u;
    require(minicz::CZ1SysEx::encodeToneDump(validTone, 0u,
            minicz::CZ1SysExFormat::Legacy128, 0x30u,
            encodedLegacy.data(), encodedLegacy.size(), encodedLegacySize) &&
            encodedLegacySize == encodedLegacy.size(),
            "encode legacy CZ direct tone dump");
    require(minicz::CZ1SysEx::parseToneDump(encodedLegacy.data(), encodedLegacySize).valid(),
            "legacy CZ-1 SysEx encoder output parses back");
    auto requestFrame = directDump;
    requestFrame[5] = 0x22u;
    require(minicz::CZ1SysEx::parseToneDump(requestFrame.data(), requestFrame.size()).status ==
            minicz::CZ1SysExStatus::WrongCommand,
            "reject unsupported CZ tone command");

    auto badDump = directDump;
    badDump[10] = 0x10;
    require(minicz::CZ1SysEx::parseToneDump(badDump.data(), badDump.size()).status ==
            minicz::CZ1SysExStatus::InvalidNibble, "reject non-nibble SysEx payload");
    badDump = directDump; badDump[1] = 0x43;
    require(minicz::CZ1SysEx::parseToneDump(badDump.data(), badDump.size()).status ==
            minicz::CZ1SysExStatus::WrongManufacturer, "reject foreign SysEx manufacturer");
    require(minicz::CZ1SysEx::parseToneDump(directDump.data(), directDump.size() - 1u).status ==
            minicz::CZ1SysExStatus::BadFraming, "reject truncated CZ tone dump");


    // Exhaustive hidden-code coverage for the native PD transfer/window stages.
    minicz::CZ1PhaseDistortionOscillator czPd;
    czPd.setSampleRate(48000.0f);
    czPd.setFrequency(440.0f);
    czPd.setDcw(512.0f);
    for (unsigned w1 = 0; w1 < 8; ++w1) {
        for (unsigned w2 = 0; w2 < 8; ++w2) {
            for (unsigned win = 0; win < 8; ++win) {
                minicz::CZ1WaveConfig cfg{};
                cfg.line1 = static_cast<minicz::CZ1Wave>(w1);
                cfg.line2 = static_cast<minicz::CZ1Wave>(w2);
                cfg.line2Enabled = true;
                cfg.window = static_cast<minicz::CZ1Window>(win);
                czPd.setControl(cfg);
                czPd.reset();
                for (unsigned i = 0; i < 64; ++i) {
                    const float sample = czPd.process();
                    require(std::isfinite(sample), "native CZ PD output must remain finite");
                    require(sample >= -1.001f && sample <= 1.001f,
                            "native CZ PD output must remain normalized");
                }
            }
        }
    }
    czPd.setSampleRate(44100.0f);
    czPd.setFrequency(440.0f);
    require(czPd.process() >= -1.001f && czPd.process() <= 1.001f,
            "native CZ PD oscillator survives sample-rate change");

    auto renderDcwLimit = [](float frequency, float dcw) {
        minicz::CZ1PhaseDistortionOscillator oscillator;
        oscillator.setSampleRate(48000.0f);
        oscillator.setFrequency(frequency);
        oscillator.setDcw(dcw);
        minicz::CZ1WaveConfig control{};
        control.line1 = minicz::CZ1Wave::Saw;
        oscillator.setControl(control);
        oscillator.reset();
        std::array<float, 128> output{};
        for (auto& sample : output) sample = oscillator.process();
        return output;
    };
    const auto midPitchMaxDcw = renderDcwLimit(442.0f, 1023.0f);
    const auto midPitchLimitedDcw = renderDcwLimit(442.0f, 934.0f);
    float midPitchLimitError = 0.0f;
    for (std::size_t i = 0; i < midPitchMaxDcw.size(); ++i)
        midPitchLimitError += std::fabs(midPitchMaxDcw[i] - midPitchLimitedDcw[i]);
    require(midPitchLimitError < 1.0e-6f,
            "uPD933 pitch-dependent DCW limit clamps the 442 Hz phase window");
    const auto highPitchMaxDcw = renderDcwLimit(5000.0f, 1023.0f);
    const auto highPitchZeroDcw = renderDcwLimit(5000.0f, 0.0f);
    float highPitchLimitError = 0.0f;
    for (std::size_t i = 0; i < highPitchMaxDcw.size(); ++i)
        highPitchLimitError += std::fabs(highPitchMaxDcw[i] - highPitchZeroDcw[i]);
    require(highPitchLimitError < 1.0e-6f,
            "uPD933 DCW limit reaches zero at the high-frequency boundary");


    // Native envelope byte layout and the separate DCO/DCW/DCA target domains.
    minicz::CZ1Tone envTone{};
    envTone.raw[54] = 1;       // line 1 DCO END at step 1
    envTone.raw[55] = 0x7F;    // maximum DCO rate
    envTone.raw[56] = 0xC1;    // sustain + 2-semitone units + level 1
    envTone.raw[57] = 0x7F;    // fast release rate
    minicz::CZ1EnvelopeDefinition dcoDef{};
    require(minicz::CZ1EnvelopeDefinition::decode(envTone, 0,
            minicz::CZ1EnvelopeDomain::DCO, 48000.0f, dcoDef),
            "decode native CZ DCO envelope");
    require(dcoDef.endStage == 1u && dcoDef.sustainStage == 0,
            "decode native CZ envelope END and sustain");
    require(dcoDef.points[0].target == 2.0f,
            "DCO level bit selects two-semitone target units");
    require(dcoDef.points[0].rawRate == 0x7Fu,
            "retain native DCO machine rate");
    minicz::CZ1Envelope nativeEnv;
    nativeEnv.setDefinition(dcoDef);
    nativeEnv.noteOn();
    for (unsigned i = 0; i < 16; ++i) nativeEnv.process();
    require(nativeEnv.active() && nativeEnv.stage() == 0u &&
            std::fabs(nativeEnv.level() - 2.0f) < 1.0e-5f,
            "DCO envelope reaches and holds native sustain target");
    nativeEnv.noteOff();
    for (unsigned i = 0; i < 16; ++i) nativeEnv.process();
    require(!nativeEnv.active() && std::fabs(nativeEnv.level()) < 1.0e-5f,
            "DCO envelope releases to zero at END");

    envTone.raw[37] = 1;
    envTone.raw[38] = 1;
    envTone.raw[39] = 0x03;
    minicz::CZ1EnvelopeDefinition dcwDef{};
    require(minicz::CZ1EnvelopeDefinition::decode(envTone, 0,
            minicz::CZ1EnvelopeDomain::DCW, 48000.0f, dcwDef),
            "decode native CZ DCW envelope");
    require(dcwDef.points[0].target == 24.0f,
            "DCW machine level maps to phase-distortion units");
    envTone.raw[20] = 1;
    envTone.raw[22] = 0x05;
    minicz::CZ1EnvelopeDefinition dcaDef{};
    require(minicz::CZ1EnvelopeDefinition::decode(envTone, 0,
            minicz::CZ1EnvelopeDomain::DCA, 48000.0f, dcaDef),
            "decode native CZ DCA envelope");
    require(dcaDef.points[0].target == 5.0f,
            "DCA machine level maps to amplitude domain");

    minicz::CZ1Envelope slowEnv, fastEnv;
    slowEnv.setDefinition(dcaDef);
    fastEnv.setDefinition(dcaDef);
    slowEnv.noteOn();
    fastEnv.noteOn();
    for (unsigned i = 0; i < 32; ++i) {
        slowEnv.process();
        fastEnv.processScaled(2.0f);
    }
    require(fastEnv.level() > slowEnv.level(),
            "native CZ key-follow rate scaling accelerates envelope stages");


    // A parsed native tone now drives the six independent CZ envelope states
    // in the actual voice path (DCO pitch, DCW phase-warp control, DCA level).
    minicz::CZ1Tone playableTone{};
    playableTone.raw[0] = 0u; // Line A only.
    playableTone.raw[54] = 1u; // Line A DCO END.
    playableTone.raw[55] = 0x7Fu;
    playableTone.raw[56] = 0x80u; // Hold zero pitch offset.
    playableTone.raw[37] = 1u; // Line A DCW END.
    playableTone.raw[38] = 0x7Fu;
    playableTone.raw[39] = 0x80u; // Hold zero DCW.
    playableTone.raw[20] = 1u; // Line A DCA END.
    playableTone.raw[21] = 0x7Fu;
    playableTone.raw[22] = 0xFFu; // Sustain at full native DCA level.
    playableTone.raw[23] = 0x7Fu;
    playableTone.raw[24] = 0u; // Release to silence.
    minicz::Voice nativeVoice;
    nativeVoice.setSampleRate(48000.0f);
    require(nativeVoice.setTone(playableTone) && nativeVoice.hasTone(),
            "voice accepts a native CZ tone");
    nativeVoice.noteOn(60u, 1.0f);
    bool nativeVoiceAudible = false;
    for (unsigned i = 0; i < 2048u; ++i) {
        const float sample = nativeVoice.process();
        require(std::isfinite(sample), "native-envelope voice output remains finite");
        nativeVoiceAudible = nativeVoiceAudible || std::fabs(sample) > 1.0e-6f;
    }
    require(nativeVoiceAudible, "native CZ DCA envelope reaches audible voice output");
    nativeVoice.noteOff();
    for (unsigned i = 0; i < 256u; ++i) nativeVoice.process();
    require(!nativeVoice.active(), "native CZ DCA envelope ends the released voice");

    // The native voice must consume the CZ waveform/window control word,
    // not the generic prototype oscillator's waveform selector.
    auto renderNativeWave = [](std::uint8_t waveCode) {
        minicz::CZ1Tone tone{};
        tone.raw[0] = 0u;
        tone.raw[14] = static_cast<std::uint8_t>(waveCode << 5u);
        tone.raw[54] = 1u; tone.raw[55] = 0x7Fu; tone.raw[56] = 0x80u;
        tone.raw[37] = 1u; tone.raw[38] = 0x7Fu; tone.raw[39] = 0xFFu; // Sustain near full DCW to expose wave-transfer differences.
        tone.raw[20] = 1u; tone.raw[21] = 0x7Fu; tone.raw[22] = 0xFFu;
        tone.raw[23] = 0x7Fu; tone.raw[24] = 0u;
        minicz::Voice voice;
        voice.setSampleRate(48000.0f);
        voice.setTone(tone);
        voice.noteOn(60u, 1.0f);
        std::array<float, 256> samples{};
        for (auto& sample : samples) sample = voice.process();
        return samples;
    };
    const auto nativeSaw = renderNativeWave(0u);
    const auto nativeSquare = renderNativeWave(1u);
    float waveformDifference = 0.0f;
    for (std::size_t i = 0; i < nativeSaw.size(); ++i)
        waveformDifference += std::fabs(nativeSaw[i] - nativeSquare[i]);
    require(waveformDifference > 0.01f,
            "native voice renderer responds to the CZ waveform control word");

    auto renderVibrato = [](bool enabled) {
        minicz::CZ1Tone tone{};
        tone.raw[0] = 0u;
        tone.raw[4] = enabled ? 0x04u : 0u; // Saw vibrato, or off.
        tone.raw[9] = 0x00u;
        tone.raw[10] = 0x20u;               // Native vibrato rate.
        tone.raw[13] = enabled ? 0x01u : 0u; // Small nonzero depth.
        tone.raw[54] = 1u; tone.raw[55] = 0x7Fu; tone.raw[56] = 0x80u;
        tone.raw[37] = 1u; tone.raw[38] = 0x7Fu; tone.raw[39] = 0xFFu;
        tone.raw[20] = 1u; tone.raw[21] = 0x7Fu; tone.raw[22] = 0xFFu;
        tone.raw[23] = 0x7Fu; tone.raw[24] = 0u;
        minicz::Voice voice;
        voice.setSampleRate(48000.0f);
        voice.setTone(tone);
        voice.noteOn(60u, 1.0f);
        std::array<float, 1024> samples{};
        for (auto& sample : samples) sample = voice.process();
        return samples;
    };
    const auto noVibrato = renderVibrato(false);
    const auto withVibrato = renderVibrato(true);
    float vibratoDifference = 0.0f;
    for (std::size_t i = 0; i < noVibrato.size(); ++i)
        vibratoDifference += std::fabs(noVibrato[i] - withVibrato[i]);
    require(vibratoDifference > 0.01f,
            "native CZ vibrato rate and depth alter the rendered pitch");

    auto renderModWheel = [](std::uint8_t wheel) {
        minicz::CZ1Tone tone{};
        tone.raw[0] = 0u;
        tone.raw[4] = 0x04u; // Saw vibrato; CC1 scales its programmed depth.
        tone.raw[9] = 0x00u;
        tone.raw[10] = 0x20u;
        tone.raw[13] = 0x01u;
        tone.raw[54] = 1u; tone.raw[55] = 0x7Fu; tone.raw[56] = 0x80u;
        tone.raw[37] = 1u; tone.raw[38] = 0x7Fu; tone.raw[39] = 0xFFu;
        tone.raw[20] = 1u; tone.raw[21] = 0x7Fu; tone.raw[22] = 0xFFu;
        tone.raw[23] = 0x7Fu; tone.raw[24] = 0u;
        minicz::Voice voice;
        voice.setSampleRate(48000.0f);
        voice.setTone(tone);
        voice.setModulationWheel(static_cast<float>(wheel) / 127.0f);
        voice.noteOn(60u, 1.0f);
        std::array<float, 1024> samples{};
        for (auto& sample : samples) sample = voice.process();
        return samples;
    };
    const auto wheelOff = renderModWheel(0u);
    const auto wheelFull = renderModWheel(127u);
    float modWheelDifference = 0.0f;
    for (std::size_t i = 0; i < wheelOff.size(); ++i)
        modWheelDifference += std::fabs(wheelOff[i] - wheelFull[i]);
    require(modWheelDifference > 0.01f,
            "MIDI modulation wheel increases native patch vibrato depth");
    minicz::CZ1Tone synthModTone{};
    synthModTone.raw[0] = 0u;
    synthModTone.raw[4] = 0x04u;
    synthModTone.raw[10] = 0x20u;
    synthModTone.raw[13] = 0x01u;
    synthModTone.raw[54] = 1u; synthModTone.raw[55] = 0x7Fu; synthModTone.raw[56] = 0x80u;
    synthModTone.raw[37] = 1u; synthModTone.raw[38] = 0x7Fu; synthModTone.raw[39] = 0xFFu;
    synthModTone.raw[20] = 1u; synthModTone.raw[21] = 0x7Fu; synthModTone.raw[22] = 0xFFu;
    synthModTone.raw[23] = 0x7Fu; synthModTone.raw[24] = 0u;
    auto renderOperationModulationEnabled = [&](bool enabled) {
        minicz::Synth synth;
        synth.setSampleRate(48000.0f);
        synth.setTone(synthModTone);
        synth.setModulationWheel(127u);
        synth.setModulationEnabled(enabled);
        synth.noteOn(60u, 100u);
        std::array<float, 1024> samples{};
        for (auto& sample : samples) sample = synth.process();
        return samples;
    };
    const auto enabledWheel = renderOperationModulationEnabled(true);
    const auto disabledWheel = renderOperationModulationEnabled(false);
    float enableDifference = 0.0f;
    for (std::size_t i = 0; i < enabledWheel.size(); ++i)
        enableDifference += std::fabs(enabledWheel[i] - disabledWheel[i]);
    require(enableDifference > 0.01f,
            "operation-memory modulation enable gates the modulation wheel");


    auto renderNativeModulation = [](std::uint8_t mode, bool mutePrevious = false) {
        minicz::CZ1Tone tone{};
        tone.raw[0] = 3u; // Both physical lines.
        tone.raw[15] = static_cast<std::uint8_t>((mode << 3u) | (mutePrevious ? 0x04u : 0u));
        tone.raw[71] = 0x20u; // Line B square: distinguish paired-line routing from line A.
        for (const std::size_t off : {std::size_t{0}, std::size_t{57}}) {
            tone.raw[54u + off] = 1u; tone.raw[55u + off] = 0x7Fu;
            tone.raw[56u + off] = 0x80u;
            tone.raw[37u + off] = 1u; tone.raw[38u + off] = 0x7Fu;
            tone.raw[39u + off] = 0xFFu;
            tone.raw[20u + off] = 1u; tone.raw[21u + off] = 0x7Fu;
            tone.raw[22u + off] = 0xFFu;
            tone.raw[23u + off] = 0x7Fu; tone.raw[24u + off] = 0u;
        }
        minicz::Voice voice;
        voice.setSampleRate(48000.0f);
        voice.setTone(tone);
        voice.noteOn(60u, 1.0f);
        std::array<float, 1024> samples{};
        for (auto& sample : samples) sample = voice.process();
        return samples;
    };
    const auto additive = renderNativeModulation(0u);
    const auto noModAlias = renderNativeModulation(1u);
    const auto noiseOne = renderNativeModulation(3u);
    const auto ringOne = renderNativeModulation(4u);
    const auto ringAlias = renderNativeModulation(5u);
    const auto noiseOneRepeat = renderNativeModulation(3u);
    float noiseDifference = 0.0f, ringDifference = 0.0f;
    for (std::size_t i = 0; i < additive.size(); ++i) {
        noiseDifference += std::fabs(additive[i] - noiseOne[i]);
        ringDifference += std::fabs(additive[i] - ringOne[i]);
    }
    float noModAliasDifference = 0.0f, ringAliasDifference = 0.0f;
    float noiseRepeatDifference = 0.0f;
    for (std::size_t i = 0; i < additive.size(); ++i) {
        noModAliasDifference += std::fabs(additive[i] - noModAlias[i]);
        ringAliasDifference += std::fabs(ringOne[i] - ringAlias[i]);
        noiseRepeatDifference += std::fabs(noiseOne[i] - noiseOneRepeat[i]);
    }
    require(noModAliasDifference < 1.0e-6f,
            "native CZ modulation selector 1 is an alias of no modulation");
    require(ringAliasDifference < 1.0e-6f,
            "native CZ modulation selector 5 is an alias of Ring-1");
    require(noiseRepeatDifference < 1.0e-6f,
            "native CZ noise pitch sequence is deterministic for repeatable tests");
    require(noiseDifference > 0.01f,
            "native CZ Noise-1 modulation perturbs line-B phase increments");
    require(ringDifference > 0.01f,
            "native CZ Ring-1 modulation selects the line-product output");

    const auto otherPitch = renderNativeModulation(2u);
    const auto ringOtherPitch = renderNativeModulation(6u);
    const auto ringNoise = renderNativeModulation(7u);
    const auto mutePrevious = renderNativeModulation(0u, true);
    const auto ringMutePrevious = renderNativeModulation(4u, true);
    float otherPitchDifference = 0.0f, ringOtherPitchDifference = 0.0f;
    float ringNoiseDifference = 0.0f, muteDifference = 0.0f;
    float ringMuteDifference = 0.0f;
    for (std::size_t i = 0; i < additive.size(); ++i) {
        otherPitchDifference += std::fabs(additive[i] - otherPitch[i]);
        ringOtherPitchDifference += std::fabs(ringOne[i] - ringOtherPitch[i]);
        ringNoiseDifference += std::fabs(ringOne[i] - ringNoise[i]);
        muteDifference += std::fabs(additive[i] - mutePrevious[i]);
        ringMuteDifference += std::fabs(ringOne[i] - ringMutePrevious[i]);
    }
    require(otherPitchDifference > 0.01f,
            "native CZ pitch-modulation source 2 follows the preceding line output");
    require(ringOtherPitchDifference > 0.01f,
            "native CZ Ring-3 combines ring multiplication and line pitch modulation");
    require(ringNoiseDifference > 0.01f,
            "native CZ Noise-2 combines ring multiplication and clocked noise pitch modulation");
    require(muteDifference > 0.01f,
            "uPD933 output bit subtracts the preceding line from the pair sum");
    require(ringMuteDifference > 0.01f,
            "uPD933 output bit leaves the ring product when ring is enabled");

    auto renderSingleLineMuteBit = [](bool mutePrevious) {
        minicz::CZ1Tone tone{};
        tone.raw[0] = 0u; // Line A only.
        tone.raw[15] = mutePrevious ? 0x04u : 0u;
        tone.raw[54] = 1u; tone.raw[55] = 0x7Fu; tone.raw[56] = 0x80u;
        tone.raw[37] = 1u; tone.raw[38] = 0x7Fu; tone.raw[39] = 0xFFu;
        tone.raw[20] = 1u; tone.raw[21] = 0x7Fu; tone.raw[22] = 0xFFu;
        tone.raw[23] = 0x7Fu; tone.raw[24] = 0u;
        minicz::Voice voice;
        voice.setSampleRate(48000.0f);
        voice.setTone(tone);
        voice.noteOn(60u, 1.0f);
        std::array<float, 128> output{};
        for (auto& sample : output) sample = voice.process();
        return output;
    };
    const auto singleLineNormal = renderSingleLineMuteBit(false);
    const auto singleLineMute = renderSingleLineMuteBit(true);
    float singleLineMuteError = 0.0f;
    for (std::size_t i = 0; i < singleLineNormal.size(); ++i)
        singleLineMuteError += std::fabs(singleLineNormal[i] - singleLineMute[i]);
    require(singleLineMuteError < 1.0e-6f,
            "uPD933 subtract-previous bit does not silence a single active line");

    // MIDI pitch bend is applied to active voices and inherited by newly allocated voices.
    auto renderPitchBend = [](float bend) {
        minicz::Voice bendVoice;
        bendVoice.setSampleRate(48000.0f);
        bendVoice.setPitchBend(bend);
        bendVoice.noteOn(60u, 1.0f);
        std::array<float, 256> samples{};
        for (auto& sample : samples) sample = bendVoice.process();
        return samples;
    };
    const auto centeredPitch = renderPitchBend(0.0f);
    const auto bentPitch = renderPitchBend(2.0f);
    float pitchBendDifference = 0.0f;
    for (std::size_t i = 0; i < centeredPitch.size(); ++i)
        pitchBendDifference += std::fabs(centeredPitch[i] - bentPitch[i]);
    require(pitchBendDifference > 0.01f,
            "MIDI pitch bend changes active voice pitch");

    // LINE1+1' duplicates line-A patch parameters but retains two independent
    // envelope/phase states; it must remain finite and audible.
    auto doubledTone = minicz::CZ1Tone{};
    doubledTone.raw[0] = 2u;
    doubledTone.raw[54] = 1u; doubledTone.raw[55] = 0x7Fu; doubledTone.raw[56] = 0x80u;
    doubledTone.raw[37] = 1u; doubledTone.raw[38] = 0x7Fu; doubledTone.raw[39] = 0x80u;
    doubledTone.raw[20] = 1u; doubledTone.raw[21] = 0x7Fu; doubledTone.raw[22] = 0xFFu;
    doubledTone.raw[23] = 0x7Fu; doubledTone.raw[24] = 0u;
    minicz::Voice doubledVoice;
    doubledVoice.setSampleRate(48000.0f);
    doubledVoice.setTone(doubledTone);
    doubledVoice.noteOn(60u, 1.0f);
    float doubledEnergy = 0.0f;
    for (unsigned i = 0; i < 512u; ++i) {
        const float sample = doubledVoice.process();
        require(std::isfinite(sample), "duplicated native line remains finite");
        doubledEnergy += std::fabs(sample);
    }
    require(doubledEnergy > 0.01f, "LINE1+1' mode renders audible duplicated line");

    // The four CZ line configurations include LINE 2 only (code 1) and
    // independent LINE 1 + LINE 2 (code 3), in addition to LINE 1 and LINE1+1'.
    auto renderLineMode = [](std::uint8_t mode) {
        minicz::CZ1Tone tone{};
        tone.raw[0] = mode;
        for (const std::uint8_t offset : {std::uint8_t{0}, std::uint8_t{57}}) {
            tone.raw[54u + offset] = 1u; tone.raw[55u + offset] = 0x7Fu; tone.raw[56u + offset] = 0x80u;
            tone.raw[37u + offset] = 1u; tone.raw[38u + offset] = 0x7Fu; tone.raw[39u + offset] = 0x80u;
            tone.raw[20u + offset] = 1u; tone.raw[21u + offset] = 0x7Fu; tone.raw[22u + offset] = 0xFFu;
            tone.raw[23u + offset] = 0x7Fu; tone.raw[24u + offset] = 0u;
        }
        minicz::Voice voice;
        voice.setSampleRate(48000.0f);
        voice.setTone(tone);
        voice.noteOn(60u, 1.0f);
        float energy = 0.0f;
        for (unsigned i = 0; i < 512u; ++i) energy += std::fabs(voice.process());
        return energy;
    };
    require(renderLineMode(1u) > 0.01f, "LINE 2-only mode renders audible output");
    require(renderLineMode(3u) > 0.01f, "independent dual-line mode renders audible output");

    // MIDI byte stream: channel running status, real-time interleaving and SysEx.
    minicz::MidiParser midi;
    MidiCapture midiCapture{};
    const std::uint8_t midiBytes[] = {
        0x90, 60, 100, 61, 0,       // Note On, then running-status Note On with velocity zero
        0xF8,                       // realtime clock does not cancel running status
        0xF0, 0x44, 0xF8, 0x00, 0xF7, // realtime byte is excluded from SysEx payload
        0xF2, 1, 2,                 // Song Position Pointer
        0xC0, 5,                    // one-byte Program Change
        0xD0, 90,                   // channel pressure
        0xA0, 60, 70                // polyphonic key pressure
    };
    for (const auto byte : midiBytes)
        midi.feedByte(byte, captureMidi, &midiCapture);
    require(midiCapture.count == 9u, "MIDI parser emits channel, realtime and SysEx events");
    require(midiCapture.events[0].type == minicz::MidiEventType::ChannelVoice &&
            midiCapture.events[0].status == 0x90u &&
            midiCapture.events[0].data1 == 60u &&
            midiCapture.events[0].data2 == 100u, "MIDI note-on decode");
    require(midiCapture.events[1].status == 0x90u &&
            midiCapture.events[1].data1 == 61u &&
            midiCapture.events[1].data2 == 0u, "MIDI running-status velocity-zero note-on");
    require(midiCapture.events[2].type == minicz::MidiEventType::Realtime &&
            midiCapture.events[2].status == 0xF8u, "MIDI realtime event");
    require(midiCapture.events[3].type == minicz::MidiEventType::Realtime &&
            midiCapture.events[3].status == 0xF8u, "MIDI realtime inside SysEx");
    require(midiCapture.events[4].type == minicz::MidiEventType::SysEx &&
            midiCapture.events[4].sysexLength == 4u &&
            midiCapture.sysex[0] == 0xF0u && midiCapture.sysex[1] == 0x44u &&
            midiCapture.sysex[2] == 0x00u && midiCapture.sysex[3] == 0xF7u,
            "MIDI SysEx excludes interleaved realtime bytes");
    require(midiCapture.events[5].type == minicz::MidiEventType::SystemCommon &&
            midiCapture.events[5].status == 0xF2u &&
            midiCapture.events[5].dataLength == 2u, "MIDI system-common message");
    require(midiCapture.events[6].type == minicz::MidiEventType::ChannelVoice &&
            midiCapture.events[6].status == 0xC0u &&
            midiCapture.events[6].dataLength == 1u, "MIDI program change length");
    require(midiCapture.events[7].status == 0xD0u &&
            midiCapture.events[7].data1 == 90u &&
            midiCapture.events[7].dataLength == 1u, "MIDI channel aftertouch decode");
    require(midiCapture.events[8].status == 0xA0u &&
            midiCapture.events[8].data1 == 60u &&
            midiCapture.events[8].data2 == 70u, "MIDI polyphonic aftertouch decode");

    // A non-realtime status aborts an unterminated SysEx and is then parsed
    // normally; running status must recover without leaking SysEx bytes.
    minicz::MidiParser recoveryParser;
    MidiCapture recoveryCapture{};
    const std::uint8_t recoveryBytes[] = {
        0xF0u, 0x44u, 0x01u, 0x90u, 64u, 100u, 65u, 0u,
        0xF1u, 7u, 66u, 100u
    };
    for (const auto byte : recoveryBytes)
        recoveryParser.feedByte(byte, captureMidi, &recoveryCapture);
    require(recoveryCapture.count == 3u,
            "MIDI malformed SysEx abort and subsequent messages recover");
    require(recoveryCapture.events[0].type == minicz::MidiEventType::ChannelVoice &&
            recoveryCapture.events[0].data1 == 64u,
            "MIDI status terminating SysEx is processed as a new message");
    require(recoveryCapture.events[1].type == minicz::MidiEventType::ChannelVoice &&
            recoveryCapture.events[1].data1 == 65u &&
            recoveryCapture.events[1].data2 == 0u,
            "MIDI running status resumes after malformed SysEx");
    require(recoveryCapture.events[2].type == minicz::MidiEventType::SystemCommon &&
            recoveryCapture.events[2].status == 0xF1u,
            "MIDI system-common message is emitted after malformed SysEx");
    // The trailing 66,100 bytes are intentionally ignored: system-common
    // status cancels channel running status as required by MIDI 1.0.

    // Reserved MIDI 1.0 status bytes must not leak as valid events. F4/F5
    // still cancel running status; reserved realtime bytes are ignored.
    minicz::MidiParser reservedParser;
    MidiCapture reservedCapture{};
    const std::uint8_t reservedBytes[] = {
        0x90u, 60u, 100u, 0xF9u, 0xFDu, 61u, 100u,
        0xF4u, 62u, 100u, 0x90u, 63u, 100u
    };
    for (const auto byte : reservedBytes)
        reservedParser.feedByte(byte, captureMidi, &reservedCapture);
    require(reservedCapture.count == 3u &&
            reservedCapture.events[0].type == minicz::MidiEventType::ChannelVoice &&
            reservedCapture.events[0].data1 == 60u &&
            reservedCapture.events[1].type == minicz::MidiEventType::ChannelVoice &&
            reservedCapture.events[1].data1 == 61u &&
            reservedCapture.events[2].type == minicz::MidiEventType::ChannelVoice &&
            reservedCapture.events[2].data1 == 63u,
            "MIDI reserved statuses are ignored and undefined common statuses cancel running status");

    // An over-capacity SysEx is discarded as one malformed message, and the
    // parser must recover cleanly at the next channel status.
    minicz::MidiParser overflowParser;
    MidiCapture overflowCapture{};
    overflowParser.feedByte(0xF0u, captureMidi, &overflowCapture);
    for (std::size_t i = 0; i < minicz::MidiParser::MaxSysExBytes; ++i)
        overflowParser.feedByte(0x01u, captureMidi, &overflowCapture);
    overflowParser.feedByte(0xF7u, captureMidi, &overflowCapture);
    overflowParser.feedByte(0x90u, captureMidi, &overflowCapture);
    overflowParser.feedByte(67u, captureMidi, &overflowCapture);
    overflowParser.feedByte(100u, captureMidi, &overflowCapture);
    require(overflowCapture.count == 1u &&
            overflowCapture.events[0].type == minicz::MidiEventType::ChannelVoice &&
            overflowCapture.events[0].data1 == 67u,
            "oversized SysEx is discarded and MIDI parsing recovers at the next status");

    minicz::Synth untouchedSynth, pressedSynth;
    untouchedSynth.setSampleRate(48000.0f);
    pressedSynth.setSampleRate(48000.0f);
    untouchedSynth.setAftertouchParameters(99u, 15u);
    pressedSynth.setAftertouchParameters(99u, 15u);
    untouchedSynth.noteOn(60u, 100u);
    pressedSynth.noteOn(60u, 100u);
    pressedSynth.setChannelAftertouch(127u);
    float untouchedEnergy = 0.0f, pressedEnergy = 0.0f;
    for (unsigned i = 0; i < 512u; ++i) {
        untouchedEnergy += std::fabs(untouchedSynth.process());
        pressedEnergy += std::fabs(pressedSynth.process());
    }
    require(pressedEnergy > untouchedEnergy * 1.5f,
            "CZ-1 amplitude aftertouch range increases voice output");
    pressedSynth.resetAftertouch();

    minicz::PdOscillator osc;
    osc.setSampleRate(48000.0f);
    osc.setFrequency(440.0f);
    osc.setDistortion(0.8f);
    for (unsigned waveform = 0; waveform < 8; ++waveform) {
        osc.setWaveform(static_cast<minicz::PdWaveform>(waveform));
        osc.reset();
        for (int i = 0; i < 48000; ++i) {
            require(std::isfinite(osc.process()), "oscillator output must remain finite");
            require(osc.phase() >= 0.0f && osc.phase() < 1.0f,
                    "oscillator phase must remain normalized");
        }
    }

    minicz::Envelope env;
    env.setSampleRate(1000.0f);
    env.setStage(0, 0.01f, 1.0f);
    env.setStage(1, 0.02f, 0.5f);
    env.setStage(7, 0.01f, 0.0f);
    env.setSustainStage(1);
    env.noteOn();
    for (int i = 0; i < 40; ++i) env.process();
    require(env.active(), "envelope should hold at sustain");
    env.noteOff();
    for (int i = 0; i < 20; ++i) env.process();
    require(!env.active(), "envelope should finish release");

    minicz::Voice voice;
    voice.setSampleRate(48000.0f);
    minicz::VoiceParameters parameters;
    parameters.lineA.pitchDepthSemitones = 12.0f;
    parameters.lineB.pitchDepthSemitones = -12.0f;
    voice.setParameters(parameters);
    voice.noteOn(60, 0.9f);
    bool nonZero = false;
    for (int i = 0; i < 2048; ++i) {
        const float sample = voice.process();
        require(std::isfinite(sample), "voice output must remain finite");
        nonZero = nonZero || std::fabs(sample) > 1.0e-6f;
    }
    require(nonZero, "voice should produce audible non-zero samples");
    voice.noteOff();

    minicz::Synth toneCopySynth;
    minicz::CZ1Tone copiedCurrentTone{};
    require(!toneCopySynth.copyCurrentTone(copiedCurrentTone),
            "current-tone snapshot is unavailable before a tone is loaded");
    toneCopySynth.setTone(validTone);
    require(toneCopySynth.copyCurrentTone(copiedCurrentTone) &&
            copiedCurrentTone.raw == validTone.raw,
            "current-tone snapshot returns the active native tone");

    minicz::Synth synth;
    synth.setSampleRate(48000.0f);
    for (std::uint8_t note = 48; note < 65; ++note)
        synth.noteOn(note, 100);
    require(synth.activeVoiceCount() == minicz::Synth::VoiceCount,
            "allocator must cap active voices at sixteen");
    bool synthNonZero = false;
    for (int i = 0; i < 512; ++i) {
        const float sample = synth.process();
        require(std::isfinite(sample), "polyphonic mix must remain finite");
        synthNonZero = synthNonZero || std::fabs(sample) > 1.0e-6f;
    }
    require(synthNonZero, "polyphonic synth should produce non-zero output");
    synth.panic();
    require(synth.activeVoiceCount() == 0, "panic must stop all voices");

    minicz::Synth dryStereoSynth;
    dryStereoSynth.setSampleRate(48000.0f);
    dryStereoSynth.noteOn(60u, 110u);
    for (unsigned i = 0; i < 32u; ++i) {
        float left = 0.0f, right = 0.0f;
        dryStereoSynth.processStereo(left, right);
        require(std::fabs(left - right) < 1.0e-7f,
                "disabled stereo chorus preserves dual-mono output");
    }

    minicz::Synth chorusSynth;
    chorusSynth.setSampleRate(48000.0f);
    chorusSynth.setChorusParameters(true, 80u, 127u, 127u);
    chorusSynth.noteOn(60u, 110u);
    float chorusStereoDifference = 0.0f;
    for (unsigned i = 0; i < 4096u; ++i) {
        float left = 0.0f, right = 0.0f;
        chorusSynth.processStereo(left, right);
        require(std::isfinite(left) && std::isfinite(right),
                "stereo chorus output remains finite");
        if (i >= 1024u) chorusStereoDifference += std::fabs(left - right);
    }
    require(chorusStereoDifference > 0.01f,
            "enabled stereo chorus creates distinct left and right outputs");

    auto makePerformanceChorus = [&](bool tone1Chorus, bool tone2Chorus) {
        minicz::Synth performanceSynth;
        performanceSynth.setSampleRate(48000.0f);
        performanceSynth.setTone(pitchTone);
        performanceSynth.setSecondaryTone(pitchTone);
        performanceSynth.setPerformance(minicz::CZ1PerformanceMode::ToneMix,
                                        24u, 15u, 15u, true, true);
        performanceSynth.setChorusParameters(true, 80u, 127u, 127u);
        performanceSynth.setPerformanceChorus(tone1Chorus, tone2Chorus);
        performanceSynth.noteOn(60u, 110u);
        std::array<float, 2048> left{}, right{};
        for (std::size_t i = 0; i < left.size(); ++i)
            performanceSynth.processStereo(left[i], right[i]);
        return std::pair{left, right};
    };
    const auto oneEngineChorus = makePerformanceChorus(true, false);
    const auto noEngineChorus = makePerformanceChorus(false, false);
    float perEngineChorusDifference = 0.0f;
    for (std::size_t i = 1024u; i < oneEngineChorus.first.size(); ++i) {
        perEngineChorusDifference += std::fabs(oneEngineChorus.first[i] -
                                               noEngineChorus.first[i]);
        perEngineChorusDifference += std::fabs(oneEngineChorus.second[i] -
                                               noEngineChorus.second[i]);
    }
    require(perEngineChorusDifference > 0.01f,
            "CZ-1 performance chorus can be enabled for only one tone engine");

    auto renderMidiLevel = [](std::uint8_t volume, std::uint8_t expression) {
        minicz::Synth levelSynth;
        levelSynth.setSampleRate(48000.0f);
        levelSynth.setMidiVolume(volume);
        levelSynth.setMidiExpression(expression);
        levelSynth.noteOn(60u, 110u);
        float energy = 0.0f;
        for (unsigned i = 0; i < 1024u; ++i)
            energy += std::fabs(levelSynth.process());
        return energy;
    };
    const float fullLevel = renderMidiLevel(127u, 127u);
    const float halfVolume = renderMidiLevel(64u, 127u);
    const float halfExpression = renderMidiLevel(127u, 64u);
    require(fullLevel > 0.01f && halfVolume > 0.0f && halfExpression > 0.0f,
            "MIDI volume and expression retain an audible output path");
    require(halfVolume < fullLevel && halfExpression < fullLevel,
            "MIDI CC7 volume and CC11 expression attenuate the synth output");

    auto renderSynthModWheel = [](std::uint8_t wheel) {
        minicz::CZ1Tone tone{};
        tone.raw[0] = 0u;
        tone.raw[4] = 0x04u;
        tone.raw[9] = 0x00u; tone.raw[10] = 0x20u; tone.raw[13] = 0x01u;
        tone.raw[54] = 1u; tone.raw[55] = 0x7Fu; tone.raw[56] = 0x80u;
        tone.raw[37] = 1u; tone.raw[38] = 0x7Fu; tone.raw[39] = 0xFFu;
        tone.raw[20] = 1u; tone.raw[21] = 0x7Fu; tone.raw[22] = 0xFFu;
        tone.raw[23] = 0x7Fu; tone.raw[24] = 0u;
        minicz::Synth wheelSynth;
        wheelSynth.setSampleRate(48000.0f);
        wheelSynth.setTone(tone);
        wheelSynth.setModulationWheel(wheel);
        wheelSynth.noteOn(60u, 110u);
        float energy = 0.0f;
        for (unsigned i = 0; i < 1024u; ++i)
            energy += std::fabs(wheelSynth.process());
        return energy;
    };
    const float wheelZeroEnergy = renderSynthModWheel(0u);
    const float wheelFullEnergy = renderSynthModWheel(127u);
    require(wheelZeroEnergy > 0.0f && wheelFullEnergy > 0.0f,
            "MIDI modulation wheel preserves native voice output");

    auto renderLiveWheelChange = [](bool moveWheel) {
        minicz::CZ1Tone tone{};
        tone.raw[0] = 0u;
        tone.raw[4] = 0x04u;
        tone.raw[9] = 0x00u; tone.raw[10] = 0x20u; tone.raw[13] = 0x01u;
        tone.raw[54] = 1u; tone.raw[55] = 0x7Fu; tone.raw[56] = 0x80u;
        tone.raw[37] = 1u; tone.raw[38] = 0x7Fu; tone.raw[39] = 0xFFu;
        tone.raw[20] = 1u; tone.raw[21] = 0x7Fu; tone.raw[22] = 0xFFu;
        tone.raw[23] = 0x7Fu; tone.raw[24] = 0u;
        minicz::Synth liveSynth;
        liveSynth.setSampleRate(48000.0f);
        liveSynth.setTone(tone);
        liveSynth.noteOn(60u, 110u);
        for (unsigned i = 0; i < 256u; ++i) liveSynth.process();
        if (moveWheel) liveSynth.setModulationWheel(127u);
        float energy = 0.0f;
        for (unsigned i = 0; i < 512u; ++i)
            energy += std::fabs(liveSynth.process());
        return energy;
    };
    const float liveWheelBase = renderLiveWheelChange(false);
    const float liveWheelMoved = renderLiveWheelChange(true);
    require(std::fabs(liveWheelBase - liveWheelMoved) > 1.0e-5f,
            "MIDI CC1 updates vibrato depth on voices that are already sounding");

    std::cout << "MiniCZ1 engine smoke tests passed\n";
    return 0;
}
