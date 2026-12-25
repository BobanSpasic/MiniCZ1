/* SPDX-License-Identifier: GPL-3.0-only */
#include "minicz/cz1_sysex.h"
#include "minicz/tone_bank.h"

#include <array>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

namespace {
bool readFile(const char* path, std::vector<std::uint8_t>& bytes,
              std::size_t limit) {
    std::ifstream file(path, std::ios::binary);
    if (!file) return false;
    file.seekg(0, std::ios::end);
    const std::streamoff length = file.tellg();
    if (length <= 0 || static_cast<std::uint64_t>(length) > limit) return false;
    file.seekg(0, std::ios::beg);
    if (!file) return false;
    bytes.resize(static_cast<std::size_t>(length));
    file.read(reinterpret_cast<char*>(bytes.data()), length);
    return file.good() || file.gcount() == length;
}

bool writeFile(const char* path, const std::uint8_t* data, std::size_t size) {
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    if (!file) return false;
    file.write(reinterpret_cast<const char*>(data),
               static_cast<std::streamsize>(size));
    file.close();
    return static_cast<bool>(file);
}

bool parseNumber(const char* text, unsigned min, unsigned max,
                 unsigned& value) {
    if (!text || !*text) return false;
    try {
        std::size_t used = 0;
        const unsigned long parsed = std::stoul(text, &used, 10);
        if (used != std::string(text).size() || parsed < min || parsed > max)
            return false;
        value = static_cast<unsigned>(parsed);
        return true;
    } catch (...) { return false; }
}

void usage(const char* exe) {
    std::cerr
        << "MiniCZ1 tone-bank utility\n"
        << "  " << exe << " list bank.mczb\n"
        << "  " << exe << " import-syx input.syx output.mczb\n"
        << "  " << exe << " export-syx bank.mczb output.syx [channel 1-16] [native|legacy]\n"
        << "Imports direct 0x30 tone dumps; slot-addressed and operation-memory "
           "transfer streams are not bank files.\n"
        << "Export packs populated slots in ascending order into a direct 0x30 "
           "SysEx bank.\n";
}
}

int main(int argc, char** argv) {
    if (argc < 3) { usage(argv[0]); return 2; }
    const std::string command = argv[1];
    constexpr std::size_t MaxSysexBytes = minicz::CZ1SysEx::MaxBankTones * 295u;

    if (command == "list") {
        if (argc != 3) { usage(argv[0]); return 2; }
        std::vector<std::uint8_t> bytes;
        minicz::CZ1ToneBank bank;
        if (!readFile(argv[2], bytes, minicz::CZ1ToneBank::SerializedSize) ||
            !bank.decode(bytes.data(), bytes.size())) {
            std::cerr << "Invalid or unreadable MiniCZ1 bank file\n";
            return 1;
        }
        unsigned populated = 0;
        for (unsigned slot = 0; slot < minicz::CZ1ToneBank::ProgramCount; ++slot) {
            minicz::CZ1Tone tone{};
            if (bank.get(static_cast<std::uint8_t>(slot), tone)) {
                ++populated;
                std::cout << (slot + 1u == bank.selectedProgram() + 1u ? "> " : "  ")
                          << "Program " << (slot + 1u) << "  ";
                for (std::size_t i = 0; i < 16u; ++i) {
                    const unsigned char ch = tone.nameData()[i];
                    std::cout << (ch >= 32u && ch <= 126u ? static_cast<char>(ch) : ' ');
                }
                std::cout << "\n";
            }
        }
        std::cout << populated << "/64 programs populated; selected program "
                  << (bank.selectedProgram() + 1u) << "\n";
        return 0;
    }

    if (command == "import-syx") {
        if (argc != 4) { usage(argv[0]); return 2; }
        std::vector<std::uint8_t> bytes;
        if (!readFile(argv[2], bytes, MaxSysexBytes)) {
            std::cerr << "Cannot read SysEx file or file exceeds 64-tone limit\n";
            return 1;
        }
        std::array<minicz::CZ1Tone, minicz::CZ1SysEx::MaxBankTones> tones{};
        std::size_t count = 0;
        if (!minicz::CZ1SysEx::parseToneBank(bytes.data(), bytes.size(),
                tones.data(), tones.size(), count)) {
            std::cerr << "Input is not a valid concatenated direct 0x30 tone bank\n";
            return 1;
        }
        minicz::CZ1ToneBank bank;
        for (std::size_t i = 0; i < count; ++i) {
            if (!bank.set(static_cast<std::uint8_t>(i), tones[i])) {
                std::cerr << "Invalid tone at SysEx bank position " << (i + 1u) << "\n";
                return 1;
            }
        }
        bank.setSelectedProgram(0u);
        std::array<std::uint8_t, minicz::CZ1ToneBank::SerializedSize> encoded{};
        if (!bank.encode(encoded.data(), encoded.size()) ||
            !writeFile(argv[3], encoded.data(), encoded.size())) {
            std::cerr << "Could not write MiniCZ1 bank file\n";
            return 1;
        }
        std::cout << "Imported " << count << " tone(s) into " << argv[3] << "\n";
        return 0;
    }

    if (command == "export-syx") {
        if (argc < 4 || argc > 6) { usage(argv[0]); return 2; }
        unsigned channel = 1u;
        if (argc >= 5 && !parseNumber(argv[4], 1u, 16u, channel)) {
            usage(argv[0]); return 2;
        }
        minicz::CZ1SysExFormat format = minicz::CZ1SysExFormat::Native144;
        if (argc == 6) {
            const std::string value = argv[5];
            if (value == "legacy") format = minicz::CZ1SysExFormat::Legacy128;
            else if (value != "native") { usage(argv[0]); return 2; }
        }
        std::vector<std::uint8_t> bytes;
        minicz::CZ1ToneBank bank;
        if (!readFile(argv[2], bytes, minicz::CZ1ToneBank::SerializedSize) ||
            !bank.decode(bytes.data(), bytes.size())) {
            std::cerr << "Invalid or unreadable MiniCZ1 bank file\n";
            return 1;
        }
        std::array<minicz::CZ1Tone, minicz::CZ1SysEx::MaxBankTones> tones{};
        std::size_t count = 0;
        for (unsigned slot = 0; slot < minicz::CZ1ToneBank::ProgramCount; ++slot) {
            minicz::CZ1Tone tone{};
            if (bank.get(static_cast<std::uint8_t>(slot), tone))
                tones[count++] = tone;
        }
        if (count == 0u) {
            std::cerr << "Bank contains no tones\n";
            return 1;
        }
        const std::size_t frameSize = format == minicz::CZ1SysExFormat::Native144
            ? 295u : 263u;
        std::vector<std::uint8_t> output(count * frameSize);
        std::size_t written = 0;
        if (!minicz::CZ1SysEx::encodeToneBank(tones.data(), count,
                static_cast<std::uint8_t>(channel - 1u), format,
                output.data(), output.size(), written) ||
            !writeFile(argv[3], output.data(), written)) {
            std::cerr << "Could not encode/write SysEx bank\n";
            return 1;
        }
        std::cout << "Exported " << count << " tone(s) on MIDI channel "
                  << channel << " as " << (format == minicz::CZ1SysExFormat::Native144
                      ? "native 144-byte" : "legacy 128-byte")
                  << " tone frames to " << argv[3] << "\n";
        return 0;
    }

    usage(argv[0]);
    return 2;
}
