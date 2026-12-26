// tools/dbpf_inspect/main.cpp
//
// Read-only CLI inspector for The Sims 4 DBPF 2.1 (.package) files.
// Reports header info, compression breakdown, type ID histogram, and can
// optionally verify decompression of every entry in the archive.

#include "assets/compression.hpp"
#include "assets/dbpf.hpp"

#include <algorithm>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace {

// Subset of known resource Type IDs observed from live engine introspection.
const char* known_type_name(uint32_t type_id) noexcept {
    switch (type_id) {
        case 0x220557DAu: return "STBL";
        case 0xE882D22Fu: return "INTERACTION";
        case 0x0C772E27u: return "ACTION";
        case 0x6017E896u: return "BUFF";
        case 0x5B02819Eu: return "OBJECT_STATE";
        case 0x7DF2169Cu: return "SNIPPET";
        case 0xEE17C6ADu: return "ANIMATION";
        case 0xEB97F823u: return "RECIPE";
        case 0xB61DE6B4u: return "OBJECT";
        case 0x339BC5BDu: return "STATISTIC";
        case 0x598F28E7u: return "SITUATION_GOAL";
        case 0xCB5FDDC7u: return "TRAIT";
        case 0x0069453Eu: return "OBJECTIVE";
        case 0x03B33DDFu: return "TUNING_XML";
        case 0x545AC67Au: return "SIMDATA";
        default:          return "";
    }
}

void print_usage(const char* argv0) {
    std::cerr << "Usage: " << argv0 << " <path-to.package> [--dump-types] [--verify-all]\n";
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        print_usage(argv[0]);
        return 1;
    }

    const std::string pkg_path = argv[1];
    bool dump_types = false;
    bool verify_all = false;
    for (int i = 2; i < argc; ++i) {
        const std::string flag = argv[i];
        if (flag == "--dump-types") {
            dump_types = true;
        } else if (flag == "--verify-all") {
            verify_all = true;
        } else {
            std::cerr << "Unknown option: " << flag << '\n';
            print_usage(argv[0]);
            return 1;
        }
    }

    opents4::assets::DbpfPackage pkg;
    std::string error;
    if (!pkg.open(pkg_path, error)) {
        std::cerr << "Error opening package: " << error << '\n';
        return 2;
    }

    const auto& hdr = pkg.header();
    std::cout << "Package: " << pkg.path().string() << '\n'
              << "File size: " << pkg.file_size() << " bytes\n"
              << "DBPF version: " << hdr.major_version << '.' << hdr.minor_version << '\n'
              << "Entries: " << hdr.index_entry_count << '\n'
              << "Index offset: 0x" << std::hex << hdr.index_offset << std::dec
              << " (" << hdr.index_size << " bytes)\n"
              << "Index flags: 0x" << std::hex << hdr.index_flags << std::dec << '\n';

    // Aggregate compression codec and type ID histograms.
    std::unordered_map<uint16_t, size_t> comp_counts;
    std::unordered_map<uint32_t, size_t> type_counts;
    for (const auto& entry : pkg.entries()) {
        comp_counts[entry.compression_type]++;
        type_counts[entry.key.type]++;
    }

    std::cout << "\nCompression breakdown:\n";
    for (const auto& [comp, count] : comp_counts) {
        std::cout << "  0x" << std::hex << std::setw(4) << std::setfill('0') << comp
                  << std::dec << std::setfill(' ') << "  "
                  << std::left << std::setw(20) << opents4::assets::compression_type_name(comp)
                  << std::right << count << '\n';
    }

    std::vector<std::pair<uint32_t, size_t>> sorted_types(type_counts.begin(), type_counts.end());
    std::sort(sorted_types.begin(), sorted_types.end(),
              [](const auto& a, const auto& b) { return a.second > b.second; });

    const size_t limit = dump_types ? sorted_types.size() : std::min<size_t>(sorted_types.size(), 12);
    std::cout << "\nResource types (" << sorted_types.size() << " unique):\n";
    for (size_t i = 0; i < limit; ++i) {
        const auto [type_id, count] = sorted_types[i];
        const char* name = known_type_name(type_id);
        std::cout << "  0x" << std::hex << std::setw(8) << std::setfill('0') << type_id
                  << std::dec << std::setfill(' ') << "  "
                  << std::setw(8) << count
                  << (name[0] ? std::string("  ") + name : "") << '\n';
    }

    if (verify_all) {
        size_t ok = 0;
        size_t fail = 0;
        std::vector<uint8_t> payload;
        for (size_t i = 0; i < pkg.entries().size(); ++i) {
            const auto& entry = pkg.entries()[i];
            std::string read_err;
            if (pkg.read_entry(entry, payload, read_err)) {
                ++ok;
            } else {
                ++fail;
                if (fail <= 10) {
                    std::cerr << "  FAIL entry #" << i
                              << " type=0x" << std::hex << entry.key.type
                              << " inst=0x" << entry.key.instance
                              << std::dec << ": " << read_err << '\n';
                }
            }
        }
        std::cout << "\nVerify all: " << ok << " ok, " << fail << " failed\n";
        if (fail > 0) {
            return 3;
        }
    }

    return 0;
}
