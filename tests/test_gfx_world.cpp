// tests/test_gfx_world.cpp
//
// Unit tests for the clean-room Scaleform GFx movie parser (src/gfx/),
// LDNB v3 lot architecture container parser, and CASP part parser.

#include "assets/casp.hpp"
#include "assets/geom.hpp"
#include "assets/ldnb.hpp"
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

    // 2. Synthetic LDNB v3 header + table check.
    {
        std::vector<uint8_t> d(64, 0);
        std::memcpy(d.data(), "LDNB", 4);
        const uint32_t ver = 3, cnt = 2, toff = 32, soff = 48;
        std::memcpy(d.data() + 0x04, &ver, 4);
        std::memcpy(d.data() + 0x10, &cnt, 4);
        std::memcpy(d.data() + 0x14, &toff, 4);
        std::memcpy(d.data() + 0x18, &soff, 4);
        opents4::assets::LdnbArchive arch;
        std::string err;
        if (!opents4::assets::parse_ldnb(d, arch, err) ||
            arch.version != 3 || arch.table_count != 2 || arch.entries.size() != 2) {
            std::cerr << "[FAIL] LDNB parse_ldnb failed: " << err << '\n';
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
