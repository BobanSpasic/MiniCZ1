/* SPDX-License-Identifier: GPL-3.0-only */
#include "minicz/operation_memory.h"

#include <array>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {
void require(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(1);
    }
}

bool writeBytes(const fs::path& path, const std::uint8_t* data,
                std::size_t size) {
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    if (!file) return false;
    file.write(reinterpret_cast<const char*>(data),
               static_cast<std::streamsize>(size));
    return static_cast<bool>(file);
}

std::vector<std::uint8_t> readBytes(const fs::path& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) return {};
    return std::vector<std::uint8_t>(
        std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
}

std::string quote(const fs::path& path) {
    return "\"" + path.string() + "\"";
}

int run(const fs::path& executable, const std::string& arguments) {
    return std::system((quote(executable) + " " + arguments).c_str());
}
}

int main(int argc, char** argv) {
    require(argc == 2, "CLI executable path supplied by CTest");
    const fs::path executable = fs::absolute(argv[1]);
    const fs::path directory = fs::temp_directory_path() /
                               "minicz_ops_cli_regression";
    std::error_code ec;
    fs::remove_all(directory, ec);
    require(!ec && fs::create_directories(directory),
            "create isolated temporary test directory");

    const fs::path bankPath = directory / "test.ops";
    const fs::path recordPath = directory / "tone-mix.bin";
    const fs::path exportPath = directory / "export.bin";

    minicz::CZ1OperationMemoryBank initial;
    minicz::CZ1OperationMemory normal{};
    normal.raw[0] = 0u;
    normal.raw[1] = 30u;
    normal.raw[2] = 1u;
    normal.raw[3] = 40u;
    normal.raw[6] = 3u;
    normal.raw[7] = 50u;
    normal.raw[8] = 0u;
    normal.raw[11] = 69u;
    require(initial.set(0u, normal), "prepare existing NORMAL slot");

    minicz::CZ1OperationMemory split{};
    split.raw[0] = 2u;
    split.raw[1] = 10u;
    split.raw[6] = 3u;
    split.raw[7] = 50u;
    split.raw[8] = 0u;
    split.raw[10] = 2u;
    split.raw[11] = 0x21u;
    split.raw[9] = 0x10u;
    split.raw[12] = 2u;
    split.raw[13] = 24u;
    split.raw[14] = 67u;
    split.raw[15] = 73u;
    split.raw[16] = 15u;
    split.raw[17] = 11u;
    split.raw[18] = 0x82u;
    split.raw[19] = 0x81u;
    require(initial.set(9u, split), "prepare unrelated KEY SPLIT slot");

    std::array<std::uint8_t,
        minicz::CZ1OperationMemoryBank::SerializedSize> initialBytes{};
    require(initial.encode(initialBytes.data(), initialBytes.size()),
            "encode initial operation bank");
    require(writeBytes(bankPath, initialBytes.data(), initialBytes.size()),
            "write initial operation bank");

    minicz::CZ1OperationMemory mix{};
    mix.raw[0] = 1u;
    mix.raw[1] = 20u;
    mix.raw[6] = 3u;
    mix.raw[7] = 50u;
    mix.raw[8] = 0u;
    mix.raw[10] = 1u;
    mix.raw[11] = 66u;
    mix.raw[12] = 70u;
    mix.raw[13] = 15u;
    mix.raw[14] = 12u;
    mix.raw[15] = 0x21u;
    mix.raw[16] = 0x11u;
    require(mix.valid(), "prepare valid TONE MIX record");
    require(writeBytes(recordPath, mix.raw.data(), mix.raw.size()),
            "write 20-byte import record");

    require(run(executable, "import-record " + quote(bankPath) +
                " 5 " + quote(recordPath)) == 0,
            "CLI imports decoded record into requested slot");

    minicz::CZ1OperationMemoryBank restored;
    const auto updatedBytes = readBytes(bankPath);
    require(updatedBytes.size() == minicz::CZ1OperationMemoryBank::SerializedSize &&
            restored.decode(updatedBytes.data(), updatedBytes.size()),
            "import leaves a valid serialized bank");
    minicz::CZ1OperationMemory actual{};
    require(restored.get(0u, actual) && actual.raw == normal.raw,
            "import preserves pre-existing NORMAL slot");
    require(restored.get(9u, actual) && actual.raw == split.raw,
            "import preserves unrelated KEY SPLIT slot");
    require(restored.get(4u, actual) && actual.raw == mix.raw,
            "import stores record in requested slot");
    require(restored.selectedSlot() == 4u,
            "import selects the newly imported slot");

    // A pre-existing temporary path simulates an interrupted/contending
    // writer. The CLI must refuse the update without touching the bank.
    const fs::path blockedTemporary = bankPath.string() + ".tmp";
    const std::array<std::uint8_t, 4> blocker{{0x54u, 0x45u, 0x53u, 0x54u}};
    require(writeBytes(blockedTemporary, blocker.data(), blocker.size()),
            "create temporary-path blocker");
    const auto beforeBlockedImport = readBytes(bankPath);
    require(run(executable, "import-record " + quote(bankPath) +
                " 6 " + quote(recordPath)) != 0,
            "CLI refuses to overwrite an occupied temporary path");
    require(readBytes(bankPath) == beforeBlockedImport,
            "blocked atomic import leaves original bank unchanged");
    require(readBytes(blockedTemporary) ==
                std::vector<std::uint8_t>(blocker.begin(), blocker.end()),
            "blocked atomic import preserves temporary-path owner");
    require(fs::remove(blockedTemporary),
            "remove temporary-path blocker");

    require(run(executable, "export-record " + quote(bankPath) +
                " 5 " + quote(exportPath)) == 0,
            "CLI exports decoded record");
    require(readBytes(exportPath) ==
                std::vector<std::uint8_t>(mix.raw.begin(), mix.raw.end()),
            "exported record matches all 20 imported bytes");

    const fs::path newBankPath = directory / "new.ops";
    require(run(executable, "import-record " + quote(newBankPath) +
                " 3 " + quote(recordPath)) == 0,
            "CLI creates a new bank when destination does not exist");
    minicz::CZ1OperationMemoryBank newBank;
    const auto newBankBytes = readBytes(newBankPath);
    require(newBankBytes.size() == minicz::CZ1OperationMemoryBank::SerializedSize &&
            newBank.decode(newBankBytes.data(), newBankBytes.size()) &&
            newBank.get(2u, actual) && actual.raw == mix.raw,
            "new bank contains imported record in requested slot");
    require(run(executable, "export-record " + quote(newBankPath) +
                " 1 " + quote(exportPath)) != 0,
            "CLI refuses to export an empty slot");

    const fs::path malformedPath = directory / "malformed.ops";
    const std::array<std::uint8_t, 3> malformed{{0x4Du, 0x43u, 0x5Au}};
    require(writeBytes(malformedPath, malformed.data(), malformed.size()),
            "write malformed existing bank");
    require(run(executable, "import-record " + quote(malformedPath) +
                " 1 " + quote(recordPath)) != 0,
            "CLI refuses malformed existing bank");
    require(readBytes(malformedPath) ==
                std::vector<std::uint8_t>(malformed.begin(), malformed.end()),
            "refused import leaves malformed bank untouched");

    const fs::path shortRecord = directory / "short.bin";
    require(writeBytes(shortRecord, mix.raw.data(), mix.raw.size() - 1u),
            "write truncated record");
    const auto beforeRejectedImport = readBytes(bankPath);
    require(run(executable, "import-record " + quote(bankPath) +
                " 6 " + quote(shortRecord)) != 0,
            "CLI rejects truncated operation record");
    require(readBytes(bankPath) == beforeRejectedImport,
            "rejected record does not alter existing bank");

    fs::remove_all(directory, ec);
    require(!ec, "remove temporary test directory");
    std::cout << "MiniCZ1 operation-bank CLI tests passed\n";
    return 0;
}
