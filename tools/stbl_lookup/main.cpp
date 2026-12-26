// tools/stbl_lookup/main.cpp
//
// Read-only CLI utility that opens a Sims 4 Strings_*.package via ResourceManager,
// parses its STBL v5 table, and either prints summary samples or resolves a
// specific hex string ID (e.g. 0x12345678).

#include "assets/resourceman.hpp"
#include "assets/stbl.hpp"

#include <cstdint>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "Usage: " << argv[0] << " <Strings_*.package> [0xKEY]\n";
        return 1;
    }

    opents4::assets::ResourceManager mgr;
    std::string error;
    if (!mgr.mount_package(argv[1], 100, error)) {
        std::cerr << "Error mounting package: " << error << '\n';
        return 2;
    }

    const auto stbl_keys = mgr.keys_of_type(opents4::assets::kResourceTypeStbl);
    if (stbl_keys.empty()) {
        std::cerr << "No STBL (0x220557DA) entries found in package.\n";
        return 3;
    }

    std::vector<uint8_t> payload;
    if (!mgr.read(stbl_keys.front(), payload, error)) {
        std::cerr << "Error reading STBL payload: " << error << '\n';
        return 4;
    }

    opents4::assets::StringTable table;
    if (!table.parse(payload, error)) {
        std::cerr << "Error parsing STBL: " << error << '\n';
        return 5;
    }

    std::cout << "Loaded STBL from " << argv[1] << ": " << table.size() << " strings\n";

    if (argc >= 3) {
        const uint32_t query = static_cast<uint32_t>(std::strtoul(argv[2], nullptr, 0));
        const std::string* hit = table.find(query);
        if (!hit) {
            std::cout << "Key 0x" << std::hex << query << std::dec << ": <not found>\n";
            return 6;
        }
        std::cout << "0x" << std::hex << std::setw(8) << std::setfill('0') << query
                  << std::dec << ": " << *hit << '\n';
        return 0;
    }

    // Default: print a small sample of non-empty strings.
    std::cout << "\nSample entries:\n";
    size_t shown = 0;
    for (const auto& [key, text] : table.entries()) {
        if (text.empty() || text.size() > 80) {
            continue;
        }
        std::cout << "  0x" << std::hex << std::setw(8) << std::setfill('0') << key
                  << std::dec << std::setfill(' ') << "  " << text << '\n';
        if (++shown >= 10) {
            break;
        }
    }
    return 0;
}
