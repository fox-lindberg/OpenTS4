// tests/test_gfx_world.cpp
//
// Unit tests for the clean-room Scaleform GFx movie parser (src/gfx/),
// LDNB v3 lot architecture container parser, and CASP part parser.

#include "assets/casp.hpp"
#include "assets/geom.hpp"
#include "assets/ldnb.hpp"
#include "assets/lrle.hpp"
#include "gfx/gfx_movie.hpp"

#include <cstdint>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>

namespace {

void push_u16(std::vector<uint8_t>& b, uint16_t v) {
    b.push_back(static_cast<uint8_t>(v & 0xFF));
    b.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
}
void push_u32(std::vector<uint8_t>& b, uint32_t v) {
    for (int i = 0; i < 4; ++i) b.push_back(static_cast<uint8_t>((v >> (i * 8)) & 0xFF));
}
void push_u64(std::vector<uint8_t>& b, uint64_t v) {
    push_u32(b, static_cast<uint32_t>(v & 0xFFFFFFFFULL));
    push_u32(b, static_cast<uint32_t>(v >> 32));
}

} // namespace

int run_gfx_world_tests() {
    int failures = 0;

    // 1. Synthetic Scaleform GFX movie with SymbolClass + DefineExternalImage2 + DefineSubImage + DoABC2.
    {
        std::vector<uint8_t> g;
        g.insert(g.end(), {'G', 'F', 'X', 15});
        push_u32(g, 0); // file_length patched later
        // Compact 1-byte RECT (nbits=0)
        g.push_back(0x00);
        push_u16(g, 30 << 8); // 30 fps
        push_u16(g, 1);       // 1 frame

        // Tag 9: SetBackgroundColor (rgb)
        push_u16(g, static_cast<uint16_t>((9u << 6) | 3u));
        g.insert(g.end(), {18, 34, 56});

        // Tag 76: SymbolClass ("widgets.Test")
        const std::string sym = "widgets.Test";
        const uint32_t sym_len = static_cast<uint32_t>(2 + 2 + sym.size() + 1);
        push_u16(g, static_cast<uint16_t>((76u << 6) | sym_len));
        push_u16(g, 1);
        push_u16(g, 42);
        g.insert(g.end(), sym.begin(), sym.end());
        g.push_back(0);

        // Tag 1009: DefineExternalImage2
        const std::string exp = "atlas", fn = "test_I1.dds";
        const uint32_t img_len = static_cast<uint32_t>(10 + 1 + exp.size() + 1 + fn.size());
        push_u16(g, static_cast<uint16_t>((1009u << 6) | img_len));
        push_u32(g, 7);   // id
        push_u16(g, 14);  // format
        push_u16(g, 1024);
        push_u16(g, 1024);
        g.push_back(static_cast<uint8_t>(exp.size()));
        g.insert(g.end(), exp.begin(), exp.end());
        g.push_back(static_cast<uint8_t>(fn.size()));
        g.insert(g.end(), fn.begin(), fn.end());

        // Tag 1008: DefineSubImage
        push_u16(g, static_cast<uint16_t>((1008u << 6) | 12u));
        push_u16(g, 99); push_u16(g, 7);
        push_u16(g, 10); push_u16(g, 20); push_u16(g, 110); push_u16(g, 70);

        // Tag 0: End
        push_u16(g, 0);

        const uint32_t flen = static_cast<uint32_t>(g.size());
        std::memcpy(g.data() + 4, &flen, 4);

        opents4::gfx::GfxMovie m;
        std::string err;
        if (!opents4::gfx::parse_gfx_movie(g, m, err) ||
            m.symbols.size() != 1 || m.symbols[0].class_name != sym ||
            m.external_images.size() != 1 || m.external_images[0].filename != fn ||
            m.sub_images.size() != 1 || m.sub_images[0].x2 != 110 ||
            m.bg_r != 18 || m.bg_g != 34 || m.bg_b != 56) {
            std::cerr << "[FAIL] GFX parse_gfx_movie failed: " << err << '\n';
            ++failures;
        }
    }

    // 2. Synthetic LDNB v3 bundle with FloorManager (20x15x5) + 24-bit BE footer.
    {
        std::vector<uint8_t> d;
        const uint32_t hdr_sz = 40;
        // Section 0: FloorManager (7 B: ver=13, w=20, d=15, levels=5)
        const std::vector<uint8_t> fm = {13, 0, 0, 0, 20, 15, 5};
        // Section 1: 1-byte dummy section (padded so table_a_off is 8-byte aligned)
        const std::vector<uint8_t> s1 = {0xAA};
        const uint32_t payload_bytes = static_cast<uint32_t>(fm.size() + s1.size()); // 8
        const uint32_t table_a_off = hdr_sz + payload_bytes; // 48 (8-byte aligned)
        const uint32_t table_b_off = table_a_off + 2 * 8;    // 64
        const uint32_t footer_off  = table_b_off + 3 * 12;   // 100

        d.insert(d.end(), {'L', 'D', 'N', 'B'});
        push_u32(d, 3);           // version
        push_u32(d, 0); push_u32(d, 0); // reserved
        push_u32(d, 2);           // entry_count
        push_u32(d, table_a_off); // table_a_off
        push_u32(d, footer_off);  // footer_off
        push_u32(d, hdr_sz);      // header_size
        push_u32(d, 2);           // table_b_count
        push_u32(d, table_b_off); // table_b_off
        d.insert(d.end(), fm.begin(), fm.end());
        d.insert(d.end(), s1.begin(), s1.end());
        // Table A (2 * 8 B)
        push_u32(d, 1); push_u32(d, 0);
        push_u32(d, 1); push_u32(d, 0);
        // Table B (2 * 12 B + sentinel)
        push_u64(d, opents4::assets::kLdnbKeyFloorManager); push_u32(d, 0);
        push_u64(d, 0x12345678ULL); push_u32(d, 1);
        push_u64(d, 0); push_u32(d, 2);
        // Footer (3 * 3 B big-endian offsets relative to hdr_sz)
        d.insert(d.end(), {0, 0, 0});
        d.insert(d.end(), {0, 0, static_cast<uint8_t>(fm.size())});
        d.insert(d.end(), {0, 0, static_cast<uint8_t>(payload_bytes)});

        opents4::assets::LdnbArchive arch;
        opents4::assets::LdnbFloorDims dims;
        std::string err;
        if (!opents4::assets::parse_ldnb(d, arch, err) ||
            arch.version != 3 || arch.table_count != 2 || arch.entries.size() != 2 ||
            !opents4::assets::parse_ldnb_floor_dims(arch, d, dims) ||
            dims.width != 20 || dims.depth != 15 || dims.num_levels != 5) {
            std::cerr << "[FAIL] LDNB parse_ldnb v3 failed: " << err << '\n';
            ++failures;
        }
    }

    // 4. Synthetic LRLE V002 texture exercising all 3 opcodes (u8 repeat, u16 repeat, literal run).
    {
        std::vector<uint8_t> r;
        r.insert(r.end(), {'L', 'R', 'L', 'E'});
        push_u32(r, 0x32303056u); // "V002"
        push_u16(r, 4);           // width
        push_u16(r, 1);           // height
        push_u32(r, 1);           // mip_count
        push_u32(r, 0);           // mip0 offset = 0
        push_u32(r, 3);           // palette_count = 3
        // BGRA palette entries (little-endian 0xAARRGGBB)
        push_u32(r, 0xFFFF0000u); // 0: opaque red
        push_u32(r, 0xFF00FF00u); // 1: opaque green
        push_u32(r, 0xFF0000FFu); // 2: opaque blue
        // Stream: 1px u8 repeat (idx=0), 1px u16 repeat (idx=1), 2px literal run (idx=2,0)
        r.push_back(static_cast<uint8_t>((1u << 3) | 2u)); r.push_back(0);
        r.push_back(static_cast<uint8_t>((1u << 3) | 4u)); push_u16(r, 1);
        r.push_back(static_cast<uint8_t>((2u << 2) | 1u)); r.push_back(2); r.push_back(0);

        opents4::assets::LrleHeader lh;
        std::vector<uint8_t> rgba;
        std::string err;
        if (!opents4::assets::decode_lrle_rgba(r, lh, rgba, err) ||
            rgba.size() != 16 ||
            rgba[0] != 255 || rgba[1] != 0 || rgba[2] != 0 ||
            rgba[4] != 0 || rgba[5] != 255 || rgba[6] != 0 ||
            rgba[8] != 0 || rgba[9] != 0 || rgba[10] != 255 ||
            rgba[12] != 255 || rgba[13] != 0 || rgba[14] != 0) {
            std::cerr << "[FAIL] LRLE V002 decode failed: " << err << '\n';
            ++failures;
        }
    }

    // 3. Synthetic CASP with UTF-16BE part name + 1 GEOM ref.
    {
        std::vector<uint8_t> c;
        push_u32(c, 0x29); // version
        push_u32(c, 0);    // placeholder rel_tgi
        push_u32(c, 0);    // preset count
        const std::string nm = "yfTop_Test";
        c.push_back(static_cast<uint8_t>(nm.size() * 2));
        for (char ch : nm) { c.push_back(0); c.push_back(static_cast<uint8_t>(ch)); }
        const uint32_t rel_tgi = static_cast<uint32_t>(c.size() - 8);
        std::memcpy(c.data() + 4, &rel_tgi, 4);
        c.push_back(1); // 1 TGI entry: (u64 instance, u32 group, u32 type)
        push_u64(c, 0xAABBCCDDEEFF0011ULL);
        push_u32(c, 0u);
        push_u32(c, opents4::assets::kResourceTypeGeom);

        opents4::assets::DecodedCasp casp;
        std::string err;
        if (!opents4::assets::decode_casp(c, casp, err) ||
            casp.part_name != nm || casp.geom_refs.size() != 1 ||
            casp.geom_refs[0].instance != 0xAABBCCDDEEFF0011ULL) {
            std::cerr << "[FAIL] CASP decode_casp failed: " << err << '\n';
            ++failures;
        }
    }

    return failures;
}
