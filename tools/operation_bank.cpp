/* SPDX-License-Identifier: GPL-3.0-only */
#include "minicz/operation_memory.h"

#include <array>
#include <cstdint>
#include <fstream>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

namespace {
// Bank containers and native operation records have fixed sizes. Reject both
// truncation and trailing garbage before decoding so a partial/corrupt file is
// never mistaken for a valid record.
bool readFile(const char* path, std::vector<std::uint8_t>& bytes,
              std::size_t exactSize) {
    std::ifstream file(path, std::ios::binary);
    if (!file) return false;
    file.seekg(0, std::ios::end);
    const std::streamoff length = file.tellg();
    if (length != static_cast<std::streamoff>(exactSize)) return false;
    file.seekg(0, std::ios::beg);
    bytes.resize(exactSize);
    file.read(reinterpret_cast<char*>(bytes.data()),
              static_cast<std::streamsize>(exactSize));
    return file.good() || file.gcount() == static_cast<std::streamsize>(exactSize);
}

bool writeFile(const char* path, const std::uint8_t* data, std::size_t size) {
    const std::filesystem::path destination(path);
    std::filesystem::path temporary = destination;
    temporary += ".tmp";

    // Keep the temporary file beside the destination so rename stays on the
    // same filesystem and is atomic on the supported POSIX targets.
    std::error_code ec;
    if (std::filesystem::exists(temporary, ec) || ec) return false;

    {
        std::ofstream file(temporary, std::ios::binary | std::ios::out);
        if (!file) return false;
        file.write(reinterpret_cast<const char*>(data),
                   static_cast<std::streamsize>(size));
        file.close();
        if (!file) {
            std::filesystem::remove(temporary, ec);
            return false;
        }
    }

    // Promote only after the complete temporary file has been closed and
    // checked. Keeping source and destination in the same directory avoids a
    // cross-filesystem copy; rename is atomic on the supported POSIX hosts.
    std::filesystem::rename(temporary, destination, ec);
    if (ec) {
        std::filesystem::remove(temporary, ec);
        return false;
    }
    return true;
}

bool parseSlot(const char* text, unsigned& slot) {
    if (!text || !*text) return false;
    try {
        std::size_t used = 0;
        const unsigned long value = std::stoul(text, &used, 10);
        if (used != std::string(text).size() || value < 1u || value > 64u)
            return false;
        slot = static_cast<unsigned>(value - 1u);
        return true;
    } catch (...) { return false; }
}

void usage(const char* exe) {
    std::cerr
        << "MiniCZ1 operation-memory utility\n"
        << "  " << exe << " list bank.ops\n"
        << "  " << exe << " import-record bank.ops slot-1-to-64 record20.bin\n"
        << "  " << exe << " export-record bank.ops slot-1-to-64 record20.bin\n"
        << "Record files are exactly 20 decoded operation bytes, not MIDI SysEx.\n"
        << "This tool does not invent or parse the still-unverified request frames.\n";
}
}

int main(int argc, char** argv) {
    if (argc < 3) { usage(argv[0]); return 2; }
    const std::string command = argv[1];
    std::vector<std::uint8_t> bytes;
    minicz::CZ1OperationMemoryBank bank;

    if (command == "list") {
        if (argc != 3 ||
            !readFile(argv[2], bytes, minicz::CZ1OperationMemoryBank::SerializedSize) ||
            !bank.decode(bytes.data(), bytes.size())) {
            std::cerr << "Invalid or unreadable operation bank\n";
            return 1;
        }
        unsigned populated = 0;
        for (unsigned slot = 0; slot < minicz::CZ1OperationMemoryBank::SlotCount; ++slot) {
            minicz::CZ1OperationMemory operation{};
            if (!bank.get(static_cast<std::uint8_t>(slot), operation)) continue;
            ++populated;
            const char* mode = operation.mode() == 1u ? "TONE MIX" :
                               operation.mode() == 2u ? "KEY SPLIT" : "NORMAL";
            std::cout << (slot == bank.selectedSlot() ? "> " : "  ")
                      << "Slot " << (slot + 1u) << "  " << mode << "\n";
        }
        std::cout << populated << "/64 slots populated; selected slot "
                  << (static_cast<unsigned>(bank.selectedSlot()) + 1u) << "\n";
        return 0;
    }

    if ((command != "import-record" && command != "export-record") ||
        argc != 5) {
        usage(argv[0]);
        return 2;
    }
    unsigned slot = 0;
    if (!parseSlot(argv[3], slot)) { usage(argv[0]); return 2; }

    // Import is intentionally read/validate/modify/write: never start from an
    // empty bank when an existing file is malformed, because doing so would
    // silently destroy the other 63 slots.
    if (command == "import-record") {
        std::vector<std::uint8_t> existing;
        std::error_code existenceError;
        const bool bankExists = std::filesystem::exists(argv[2], existenceError);
        if (existenceError) {
            std::cerr << "Could not inspect existing operation-bank path\n";
            return 1;
        }
        if (bankExists) {
            if (!readFile(argv[2], existing,
                          minicz::CZ1OperationMemoryBank::SerializedSize) ||
                !bank.decode(existing.data(), existing.size())) {
                std::cerr << "Existing operation bank is unreadable or invalid; refusing to overwrite it\n";
                return 1;
            }
        }
        if (!readFile(argv[4], bytes, minicz::CZ1OperationMemory::Size)) {
            std::cerr << "Record input must contain exactly 20 bytes\n";
            return 1;
        }
        minicz::CZ1OperationMemory operation{};
        for (std::size_t i = 0; i < operation.raw.size(); ++i)
            operation.raw[i] = bytes[i];
        if (!bank.set(static_cast<std::uint8_t>(slot), operation)) {
            std::cerr << "Record has invalid CZ-1 operation-memory fields\n";
            return 1;
        }
        bank.setSelectedSlot(static_cast<std::uint8_t>(slot));
        std::array<std::uint8_t, minicz::CZ1OperationMemoryBank::SerializedSize> encoded{};
        if (!bank.encode(encoded.data(), encoded.size()) ||
            !writeFile(argv[2], encoded.data(), encoded.size())) {
            std::cerr << "Could not write operation bank\n";
            return 1;
        }
        std::cout << "Imported operation record into slot " << (slot + 1u)
                  << " of " << argv[2] << "\n";
        return 0;
    }

    if (!readFile(argv[2], bytes, minicz::CZ1OperationMemoryBank::SerializedSize) ||
        !bank.decode(bytes.data(), bytes.size())) {
        std::cerr << "Invalid or unreadable operation bank\n";
        return 1;
    }
    minicz::CZ1OperationMemory operation{};
    if (!bank.get(static_cast<std::uint8_t>(slot), operation) ||
        !writeFile(argv[4], operation.raw.data(), operation.raw.size())) {
        std::cerr << "Operation slot is empty or output could not be written\n";
        return 1;
    }
    std::cout << "Exported operation record from slot " << (slot + 1u)
              << " to " << argv[4] << "\n";
    return 0;
}
