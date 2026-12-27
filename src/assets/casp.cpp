// src/assets/casp.cpp
//
// Implementation of the clean-room Sims 4 CASP (0x034AEECB) parser.

#include "assets/casp.hpp"
#include "assets/geom.hpp"
#include "assets/rle.hpp"

namespace opents4::assets {

namespace {

inline uint32_t read_u32_le(const uint8_t* p) noexcept {
    return static_cast<uint32_t>(p[0])
         | (static_cast<uint32_t>(p[1]) << 8)
         | (static_cast<uint32_t>(p[2]) << 16)
         | (static_cast<uint32_t>(p[3]) << 24);
}

inline uint64_t read_u64_le(const uint8_t* p) noexcept {
    return static_cast<uint64_t>(read_u32_le(p))
         | (static_cast<uint64_t>(read_u32_le(p + 4)) << 32);
}

} // namespace

bool decode_casp(
    std::span<const uint8_t> data,
    DecodedCasp& out,
    std::string& error
) {
    out = {};
    if (data.size() < 16) {
        error = "CASP payload too small";
        return false;
    }

    out.version = read_u32_le(data.data() + 0);
    // Offset at byte 4 is relative to byte 8 (start of TGI table).
    const uint32_t rel_tgi = read_u32_le(data.data() + 4);
    out.tgi_offset = 8u + rel_tgi;
    if (out.tgi_offset >= data.size()) {
        error = "CASP TGI table offset out of bounds";
        return false;
    }

    // Read 7-bit-length-prefixed UTF-16BE part name starting at byte 12 (after preset count).
    if (data.size() > 14) {
        size_t pos = 12;
        uint32_t byte_len = 0;
        uint32_t shift = 0;
        while (pos < out.tgi_offset && shift < 28) {
            const uint8_t b = data[pos++];
            byte_len |= static_cast<uint32_t>(b & 0x7Fu) << shift;
            if ((b & 0x80u) == 0) break;
            shift += 7;
        }
        if (pos + byte_len <= out.tgi_offset && byte_len <= 512) {
            out.part_name.reserve(byte_len / 2);
            for (size_t i = 0; i + 1 < byte_len; i += 2) {
                const uint8_t hi = data[pos + i];
                const uint8_t lo = data[pos + i + 1];
                if (hi == 0 && lo >= 32 && lo < 127) {
                    out.part_name.push_back(static_cast<char>(lo));
                }
            }
        }
    }

    // Parse trailing TGI table (u8 count + count * (u64 inst, u32 type, u32 group) or (u32,u32,u64)).
    const size_t tp = out.tgi_offset;
    const uint8_t count = data[tp];
    size_t cur = tp + 1;
    out.tgi_table.reserve(count);
    for (uint8_t i = 0; i < count && cur + 16 <= data.size(); ++i) {
        // CASP TGI order in TS4 is (u64 instance, u32 group, u32 type).
        const uint64_t inst = read_u64_le(data.data() + cur);
        const uint32_t group = read_u32_le(data.data() + cur + 8);
        const uint32_t type = read_u32_le(data.data() + cur + 12);
        core::TgiKey k{type, group, inst};
        out.tgi_table.push_back(k);
        if (type == kResourceTypeGeom) {
            out.geom_refs.push_back(k);
        } else if (type == kResourceTypeRle2) {
            out.rle2_refs.push_back(k);
        }
        cur += 16;
    }
    return true;
}

} // namespace opents4::assets
