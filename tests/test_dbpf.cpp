// tests/test_dbpf.cpp
//
// Synthetic round-trip unit tests for DBPF 2.1 header/index parsing,
// constant-field index flags, TGI lookup, zlib decompression, and error paths.

#include "assets/compression.hpp"
#include "assets/dbpf.hpp"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>
#include <zlib.h>

namespace {

void append_u16_le(std::vector<uint8_t>& buf, uint16_t v) {
    buf.push_back(static_cast<uint8_t>(v & 0xFF));
    buf.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
}

void append_u32_le(std::vector<uint8_t>& buf, uint32_t v) {
    buf.push_back(static_cast<uint8_t>(v & 0xFF));
    buf.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
    buf.push_back(static_cast<uint8_t>((v >> 16) & 0xFF));
    buf.push_back(static_cast<uint8_t>((v >> 24) & 0xFF));
}

std::vector<uint8_t> zlib_compress(const std::vector<uint8_t>& src) {
    uLongf dest_len = compressBound(static_cast<uLong>(src.size()));
    std::vector<uint8_t> dest(dest_len);
    const int rc = compress(dest.data(), &dest_len, src.data(), static_cast<uLong>(src.size()));
    if (rc != Z_OK) {
        return {};
    }
    dest.resize(dest_len);
    return dest;
}

std::filesystem::path write_temp_file(const std::string& name, const std::vector<uint8_t>& data) {
    const auto path = std::filesystem::temp_directory_path() / name;
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
    return path;
}

} // namespace

int run_dbpf_tests() {
    int failures = 0;

    // Build a synthetic DBPF 2.1 package with constant Type & Group flags:
    //   Entry 0: uncompressed raw text
    //   Entry 1: zlib-compressed text
    const std::string text0 = "OpenTS4 raw entry payload";
    const std::vector<uint8_t> raw0(text0.begin(), text0.end());

    const std::string text1 = "OpenTS4 zlib entry payload - repeated repeated repeated!";
    const std::vector<uint8_t> raw1(text1.begin(), text1.end());
    const std::vector<uint8_t> comp1 = zlib_compress(raw1);

    std::vector<uint8_t> file(96, 0);
    file[0] = 'D'; file[1] = 'B'; file[2] = 'P'; file[3] = 'F';

    const uint32_t offset0 = static_cast<uint32_t>(file.size());
    file.insert(file.end(), raw0.begin(), raw0.end());

    const uint32_t offset1 = static_cast<uint32_t>(file.size());
    file.insert(file.end(), comp1.begin(), comp1.end());

    const uint32_t index_offset = static_cast<uint32_t>(file.size());
    // Index flags: constant Type (0x01) + constant Group (0x02).
    const uint32_t shared_type = 0x220557DAu;
    const uint32_t shared_group = 0x00000000u;
    append_u32_le(file, 0x03u);
    append_u32_le(file, shared_type);
    append_u32_le(file, shared_group);

    // Entry 0 (uncompressed)
    append_u32_le(file, 0x00000001u); // instanceHi
    append_u32_le(file, 0x00000002u); // instanceLo
    append_u32_le(file, offset0);
    append_u32_le(file, static_cast<uint32_t>(raw0.size()) | 0x80000000u);
    append_u32_le(file, static_cast<uint32_t>(raw0.size()));
    append_u16_le(file, static_cast<uint16_t>(opents4::assets::CompressionType::Uncompressed));
    append_u16_le(file, 1);

    // Entry 1 (zlib)
    append_u32_le(file, 0x00000010u); // instanceHi
    append_u32_le(file, 0x00000020u); // instanceLo
    append_u32_le(file, offset1);
    append_u32_le(file, static_cast<uint32_t>(comp1.size()) | 0x80000000u);
    append_u32_le(file, static_cast<uint32_t>(raw1.size()));
    append_u16_le(file, static_cast<uint16_t>(opents4::assets::CompressionType::Zlib));
    append_u16_le(file, 1);

    const uint32_t index_size = static_cast<uint32_t>(file.size() - index_offset);

    // Patch header fields (little-endian).
    auto write_u32_at = [&](size_t pos, uint32_t v) {
        file[pos + 0] = static_cast<uint8_t>(v & 0xFF);
        file[pos + 1] = static_cast<uint8_t>((v >> 8) & 0xFF);
        file[pos + 2] = static_cast<uint8_t>((v >> 16) & 0xFF);
        file[pos + 3] = static_cast<uint8_t>((v >> 24) & 0xFF);
    };
    write_u32_at(0x04, 2);            // major version
    write_u32_at(0x08, 1);            // minor version
    write_u32_at(0x24, 2);            // entry count
    write_u32_at(0x2C, index_size);   // index size
    write_u32_at(0x40, index_offset); // 64-bit index offset (low)

    const auto temp_pkg = write_temp_file("opents4_test_valid.package", file);

    opents4::assets::DbpfPackage pkg;
    std::string err;
    if (!pkg.open(temp_pkg, err)) {
        std::cerr << "[FAIL] DbpfPackage::open failed: " << err << '\n';
        std::filesystem::remove(temp_pkg);
        return 1;
    }

    if (pkg.entries().size() != 2) {
        std::cerr << "[FAIL] expected 2 entries, got " << pkg.entries().size() << '\n';
        ++failures;
    }

    const opents4::core::TgiKey key0{shared_type, shared_group, 0x0000000100000002ULL};
    const auto* e0 = pkg.find(key0);
    if (!e0) {
        std::cerr << "[FAIL] could not find entry 0 by TGI key\n";
        ++failures;
    } else {
        std::vector<uint8_t> out0;
        if (!pkg.read_entry(*e0, out0, err) || out0 != raw0) {
            std::cerr << "[FAIL] entry 0 payload mismatch: " << err << '\n';
            ++failures;
        }
    }

    const opents4::core::TgiKey key1{shared_type, shared_group, 0x0000001000000020ULL};
    const auto* e1 = pkg.find(key1);
    if (!e1) {
        std::cerr << "[FAIL] could not find entry 1 by TGI key\n";
        ++failures;
    } else {
        std::vector<uint8_t> out1;
        if (!pkg.read_entry(*e1, out1, err) || out1 != raw1) {
            std::cerr << "[FAIL] entry 1 zlib payload mismatch: " << err << '\n';
            ++failures;
        }
    }

    // Error path: invalid magic must fail cleanly.
    const auto bad_pkg = write_temp_file("opents4_test_bad.package", std::vector<uint8_t>(96, 'X'));
    opents4::assets::DbpfPackage bad;
    if (bad.open(bad_pkg, err)) {
        std::cerr << "[FAIL] expected bad magic package to fail\n";
        ++failures;
    }

    std::filesystem::remove(temp_pkg);
    std::filesystem::remove(bad_pkg);
    return failures;
}
