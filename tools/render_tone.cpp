/* SPDX-License-Identifier: GPL-3.0-only */
#include "minicz/cz1_sysex.h"
#include "minicz/audio_output.h"
#include "minicz/synth.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <string>
#include <vector>

namespace {
void put16(std::ofstream& out, std::uint16_t value) {
    const char bytes[2] = {static_cast<char>(value & 0xFFu),
                           static_cast<char>((value >> 8u) & 0xFFu)};
    out.write(bytes, sizeof(bytes));
}
void put32(std::ofstream& out, std::uint32_t value) {
    const char bytes[4] = {static_cast<char>(value & 0xFFu),
                           static_cast<char>((value >> 8u) & 0xFFu),
                           static_cast<char>((value >> 16u) & 0xFFu),
                           static_cast<char>((value >> 24u) & 0xFFu)};
    out.write(bytes, sizeof(bytes));
}
void writeWavHeader(std::ofstream& out, std::uint32_t sampleRate,
                    std::uint32_t dataBytes) {
    out.write("RIFF", 4); put32(out, 36u + dataBytes); out.write("WAVE", 4);
    out.write("fmt ", 4); put32(out, 16u); put16(out, 1u);
    put16(out, 2u); put32(out, sampleRate);
    put32(out, sampleRate * 4u); put16(out, 4u); put16(out, 16u);
    out.write("data", 4); put32(out, dataBytes);
}
bool parseUnsigned(const char* text, unsigned& value) {
    if (!text || !*text) return false;
    char* end = nullptr;
    const unsigned long parsed = std::strtoul(text, &end, 10);
    if (*end != '\0' || parsed > std::numeric_limits<unsigned>::max()) return false;
    value = static_cast<unsigned>(parsed);
    return true;
}
void usage(const char* exe) {
    std::cerr << "Usage: " << exe
              << " input.syx output.wav [program 1-64] [note 0-127]"
                 " [velocity 1-127] [gate-seconds] [tail-seconds] [sample-rate]\n"
              << "Reads one direct CZ tone dump or a concatenated 0x30 tone bank.\n"
              << "Defaults: program 1, note 60, velocity 100, gate 1.5 s,"
                 " tail 1.0 s, 48000 Hz.\n";
}
}

int main(int argc, char** argv) {
    if (argc < 3 || argc > 9) { usage(argv[0]); return 2; }
    unsigned program = 1u, note = 60u, velocity = 100u, sampleRate = 48000u;
    if ((argc > 3 && !parseUnsigned(argv[3], program)) ||
        (argc > 4 && !parseUnsigned(argv[4], note)) ||
        (argc > 5 && !parseUnsigned(argv[5], velocity)) ||
        (argc > 8 && !parseUnsigned(argv[8], sampleRate)) ||
        program < 1u || program > 64u || note > 127u ||
        velocity < 1u || velocity > 127u ||
        (sampleRate != 44100u && sampleRate != 48000u)) {
        usage(argv[0]); return 2;
    }

    double gateSeconds = 1.5, tailSeconds = 1.0;
    try {
        if (argc > 6) gateSeconds = std::stod(argv[6]);
        if (argc > 7) tailSeconds = std::stod(argv[7]);
    } catch (...) { usage(argv[0]); return 2; }
    if (!std::isfinite(gateSeconds) || !std::isfinite(tailSeconds) ||
        gateSeconds <= 0.0 || tailSeconds < 0.0 ||
        gateSeconds + tailSeconds > 600.0) {
        usage(argv[0]); return 2;
    }

    std::ifstream input(argv[1], std::ios::binary);
    if (!input) { std::cerr << "Cannot open input SysEx file\n"; return 1; }
    std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(input)),
                                    std::istreambuf_iterator<char>());
    if (bytes.empty() || bytes.size() > 1024u * 1024u) {
        std::cerr << "Input is empty or exceeds the 1 MiB safety limit\n"; return 1;
    }

    minicz::CZ1Tone tone{};
    std::array<minicz::CZ1Tone, minicz::CZ1SysEx::MaxBankTones> tones{};
    std::size_t toneCount = 0u;
    if (minicz::CZ1SysEx::parseToneBank(bytes.data(), bytes.size(), tones.data(),
                                        tones.size(), toneCount)) {
        if (program > toneCount) {
            std::cerr << "Requested program is not present in this bank ("
                      << toneCount << " tone(s))\n"; return 1;
        }
        tone = tones[program - 1u];
    } else {
        const auto parsed = minicz::CZ1SysEx::parseToneDump(bytes.data(), bytes.size());
        if (!parsed.valid() || parsed.slot != 0xFFu || program != 1u) {
            std::cerr << "Input is not a supported direct CZ 0x30 tone dump/bank; "
                         "single-tone files use program 1\n";
            return 1;
        }
        tone = parsed.tone;
        toneCount = 1u;
    }

    const double totalSeconds = gateSeconds + tailSeconds;
    const std::uint64_t frames64 = static_cast<std::uint64_t>(
        std::ceil(totalSeconds * static_cast<double>(sampleRate)));
    if (frames64 > (std::numeric_limits<std::uint32_t>::max() / 4u)) {
        std::cerr << "Requested WAV exceeds RIFF size limit\n"; return 2;
    }
    const auto frames = static_cast<std::uint32_t>(frames64);
    const auto gateFrames = static_cast<std::uint32_t>(
        std::min<double>(frames, std::round(gateSeconds * sampleRate)));

    minicz::Synth synth;
    synth.setSampleRate(static_cast<float>(sampleRate));
    synth.setMasterVolume(128u);
    synth.setChorusParameters(false, 0u, 0u, 0u);
    synth.setTone(tone);
    synth.noteOn(static_cast<std::uint8_t>(note), static_cast<std::uint8_t>(velocity));

    std::ofstream output(argv[2], std::ios::binary);
    if (!output) { std::cerr << "Cannot create output WAV\n"; return 1; }
    writeWavHeader(output, sampleRate, frames * 4u);
    double sumSquares = 0.0;
    float peak = 0.0f;
    minicz::AudioOutputStats outputStats{};
    for (std::uint32_t frame = 0u; frame < frames; ++frame) {
        if (frame == gateFrames) synth.noteOff(static_cast<std::uint8_t>(note));
        float left = 0.0f, right = 0.0f;
        synth.processStereo(left, right);
        for (float sample : {left, right}) {
            const float finite = std::isfinite(sample) ? sample : 0.0f;
            peak = std::max(peak, std::fabs(finite));
            sumSquares += static_cast<double>(finite) * finite;
        }
        std::int16_t pcm[2]{};
        minicz::convertStereoToPcm16(left, right, false, pcm, &outputStats);
        put16(output, static_cast<std::uint16_t>(pcm[0]));
        put16(output, static_cast<std::uint16_t>(pcm[1]));
    }
    output.close();
    if (!output) { std::cerr << "Failed while writing WAV data\n"; return 1; }
    const double rms = std::sqrt(sumSquares / (static_cast<double>(frames) * 2.0));
    std::cout << "Rendered program " << program << " of " << toneCount
              << ", MIDI note " << note << ", velocity " << velocity
              << ", " << sampleRate << " Hz, " << frames << " frames\n"
              << "Peak=" << peak << " RMS=" << rms
              << " clipped samples=" << outputStats.clippedSamples
              << " non-finite samples=" << outputStats.nonFiniteSamples << "\n";
    return 0;
}
