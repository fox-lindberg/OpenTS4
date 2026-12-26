// tests/test_b4_b10.cpp
//
// Automated unit tests for Phase 2 milestones B4-B10:
//   - B4: LotArchitecture wall/floor mesh generation + level cutaway
//   - B6: CAS GEOM (0x015A1849) vertex/UV/bone/index decoder
//   - B7: InteractionState MOTIVE/MENU codec & bar fill ratio
//   - B8: AudioEngine PCM chime synthesis & clamping mix
//   - B9: DBPF 2.1 writer round-trip through DbpfPackage::open()

#include "assets/architecture.hpp"
#include "assets/dbpf.hpp"
#include "assets/dbpf_writer.hpp"
#include "assets/geom.hpp"
#include "audio/audio_engine.hpp"
#include "protocol/interaction_menu.hpp"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

namespace {

void push_u8(std::vector<uint8_t>& buf, uint8_t v) { buf.push_back(v); }
void push_u16(std::vector<uint8_t>& buf, uint16_t v) {
    buf.push_back(static_cast<uint8_t>(v & 0xFF));
    buf.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
}
void push_u32(std::vector<uint8_t>& buf, uint32_t v) {
    for (int i = 0; i < 4; ++i) buf.push_back(static_cast<uint8_t>((v >> (i * 8)) & 0xFF));
}
void push_f32(std::vector<uint8_t>& buf, float f) {
    uint32_t bits = 0;
    std::memcpy(&bits, &f, sizeof(bits));
    push_u32(buf, bits);
}

} // namespace

int run_b4_b10_tests() {
    int failures = 0;

    // B4: Architecture wall & floor mesh generation with floor-level filter.
    {
        opents4::assets::LotArchitecture arch;
        arch.walls.push_back({0, 0, 4, 0, 0, 3.0f, 0.16f});
        arch.walls.push_back({0, 0, 4, 0, 1, 3.0f, 0.16f}); // floor 1 (filtered when max_level=0)
        arch.floors.push_back({0, 0, 4, 4, 0});
        opents4::assets::ArchitectureMesh walls, floors;
        opents4::assets::build_architecture_mesh(arch, 0, walls, floors);
        if (walls.indices.size() != 30 || floors.indices.size() != 6) {
            std::cerr << "[FAIL] B4 build_architecture_mesh counts wrong: w="
                      << walls.indices.size() << " f=" << floors.indices.size() << '\n';
            ++failures;
        }
    }

    // B6: Synthetic GEOM chunk with 3 vertices (pos+uv) and 1 triangle.
    {
        std::vector<uint8_t> g;
        g.insert(g.end(), {'G', 'E', 'O', 'M'});
        push_u32(g, 12); // version
        push_u32(g, 0);  // tgi_off
        push_u32(g, 0);  // tgi_size
        push_u32(g, 0);  // embedded_id = 0
        push_u32(g, 0);  // merge_group
        push_u32(g, 0);  // sort_order
        push_u32(g, 3);  // num_verts
        push_u32(g, 2);  // num_fmts (pos, uv)
        push_u32(g, 1); push_u32(g, 1); push_u8(g, 12); // pos Float3
        push_u32(g, 3); push_u32(g, 1); push_u8(g, 8);  // uv Float2
        for (int i = 0; i < 3; ++i) {
            push_f32(g, static_cast<float>(i)); push_f32(g, 1.0f); push_f32(g, 0.0f);
            push_f32(g, 0.5f); push_f32(g, 0.25f);
        }
        push_u32(g, 1); // num_face_point_lists
        push_u8(g, 2);  // u16 indices
        push_u32(g, 3);
        push_u16(g, 0); push_u16(g, 1); push_u16(g, 2);

        opents4::assets::DecodedGeom geom;
        std::string err;
        if (!opents4::assets::decode_geom_chunk(g, {}, geom, err) ||
            geom.positions.size() != 3 || geom.indices.size() != 3) {
            std::cerr << "[FAIL] B6 decode_geom_chunk failed: " << err << '\n';
            ++failures;
        }
    }

    // B7: Motives & Pie Menu IPC codec.
    {
        opents4::protocol::InteractionState st;
        opents4::protocol::apply_interaction_line("MOTIVE\t99\tHunger\t50.0", st);
        opents4::protocol::apply_interaction_line("MENU\t123\t456\tGrab a Snack\tFood\t1", st);
        const float ratio = opents4::protocol::motive_fill_ratio(50.0f);
        const std::string cmd = opents4::protocol::format_run_interaction_cmd(99, 456, 123);
        if (st.motives.size() != 1 || st.pie_menu.size() != 1 ||
            std::fabs(ratio - 0.75f) > 1e-4f || cmd != "INTERACT\t99\t456\t123") {
            std::cerr << "[FAIL] B7 interaction_menu codec failed\n";
            ++failures;
        }
    }

    // B8: Audio chime PCM synthesis & mix clamping.
    {
        std::vector<int16_t> a, b;
        opents4::audio::synthesize_chime_pcm(440.0f, 0.05f, 0.5f, a);
        opents4::audio::synthesize_chime_pcm(660.0f, 0.05f, 0.5f, b);
        opents4::audio::mix_pcm_s16(a, b, 1.0f);
        if (a.size() < 1000) {
            std::cerr << "[FAIL] B8 audio synthesis sample count too low\n";
            ++failures;
        }
    }

    // B9: DBPF 2.1 writer round-trip through DbpfPackage::open().
    {
        const auto tmp = std::filesystem::temp_directory_path() / "opents4_b9_roundtrip.package";
        opents4::assets::DbpfWriter writer;
        const std::string payload_str = "OpenTS4 DBPF 2.1 Round-Trip Test Payload";
        const std::vector<uint8_t> payload(payload_str.begin(), payload_str.end());
        const opents4::core::TgiKey key{0x00000006u, 0x00000000u, 0x07C915B5BE2214CFULL};
        writer.add_entry(key, payload);

        std::string err;
        if (!writer.write(tmp, err)) {
            std::cerr << "[FAIL] B9 DbpfWriter::write failed: " << err << '\n';
            ++failures;
        } else {
            opents4::assets::DbpfPackage pkg;
            std::vector<uint8_t> read_back;
            if (!pkg.open(tmp, err) || pkg.entries().size() != 1 ||
                !pkg.read_entry(pkg.entries()[0], read_back, err) ||
                read_back != payload) {
                std::cerr << "[FAIL] B9 DbpfPackage round-trip failed: " << err << '\n';
                ++failures;
            }
            std::error_code ec;
            std::filesystem::remove(tmp, ec);
        }
    }

    return failures;
}
