// tests/test_b1_b6.cpp
//
// Unit tests for Phase 2 milestones B1-B6:
//   - OBJD PropertyStream v2 summary parsing (Name + Model ITG key)
//   - LiveSnapshot 12-column OBJ quaternion parsing
//   - RIG v4 skeleton bone hierarchy decoder

#include "assets/objd_index.hpp"
#include "assets/rig.hpp"
#include "protocol/live_snapshot.hpp"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>

namespace {

void push_u16(std::vector<uint8_t>& buf, uint16_t v) {
    buf.push_back(static_cast<uint8_t>(v & 0xFF));
    buf.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
}

void push_u32(std::vector<uint8_t>& buf, uint32_t v) {
    for (int i = 0; i < 4; ++i) buf.push_back(static_cast<uint8_t>((v >> (i * 8)) & 0xFF));
}

void push_u64(std::vector<uint8_t>& buf, uint64_t v) {
    push_u32(buf, static_cast<uint32_t>(v & 0xFFFFFFFFULL));
    push_u32(buf, static_cast<uint32_t>(v >> 32));
}

void push_f32(std::vector<uint8_t>& buf, float f) {
    uint32_t bits = 0;
    std::memcpy(&bits, &f, sizeof(bits));
    push_u32(buf, bits);
}

bool near(float a, float b, float eps = 1e-4f) {
    return std::fabs(a - b) <= eps;
}

} // namespace

int run_b1_b6_tests() {
    int failures = 0;

    // 1. Synthetic OBJD v2 PropertyStream with Name + Model VPXY key.
    {
        std::vector<uint8_t> buf;
        push_u16(buf, 2); // version
        push_u32(buf, 0); // placeholder table offset

        const uint32_t name_off = static_cast<uint32_t>(buf.size());
        const std::string name = "chairDiningTest";
        push_u32(buf, static_cast<uint32_t>(name.size()));
        buf.insert(buf.end(), name.begin(), name.end());

        const uint32_t model_off = static_cast<uint32_t>(buf.size());
        push_u32(buf, 4); // 4 u32 words: inst_lo, inst_hi, type, group
        push_u64(buf, 0x1122334455667788ULL);
        push_u32(buf, opents4::assets::kResourceTypeVpxy);
        push_u32(buf, 0x00000000u);

        const uint32_t table_off = static_cast<uint32_t>(buf.size());
        std::memcpy(buf.data() + 2, &table_off, sizeof(table_off));
        push_u16(buf, 2); // entry count
        push_u32(buf, opents4::assets::kObjdKeyName);
        push_u32(buf, name_off);
        push_u32(buf, opents4::assets::kObjdKeyModel);
        push_u32(buf, model_off);

        opents4::assets::ObjdSummary sum;
        std::string err;
        if (!opents4::assets::parse_objd_summary(0x42, buf, sum, err) ||
            sum.name != name || !sum.has_model_key ||
            sum.model_key.type != opents4::assets::kResourceTypeVpxy ||
            sum.model_key.instance != 0x1122334455667788ULL) {
            std::cerr << "[FAIL] OBJD parse_objd_summary failed: " << err << '\n';
            ++failures;
        }
    }

    // 2. LiveSnapshot 12-column OBJ quaternion parsing.
    {
        opents4::protocol::LiveSnapshot snap;
        opents4::protocol::apply_snapshot_line(
            "STATE\tRUNNING\t7c915b5be2214cf\tConnor\t393\t741\t1\t2\t2", snap);
        opents4::protocol::apply_snapshot_line(
            "OBJ\t101\t202\t12.5\t3.0\t45.25\t1\t1.5\t0.0\t0.7071\t0.0\t0.7071", snap);
        const bool done = opents4::protocol::apply_snapshot_line("END", snap);
        if (!done || snap.lot_objects.size() != 1 || snap.clock_speed != 2 ||
            !near(snap.lot_objects[0].qy, 0.7071f) || !near(snap.lot_objects[0].qw, 0.7071f)) {
            std::cerr << "[FAIL] LiveSnapshot OBJ quaternion parsing failed\n";
            ++failures;
        }
    }

    // 3. Synthetic RIG v4 with 2 bones (root -> spine).
    {
        std::vector<uint8_t> buf;
        push_u32(buf, 4); // major
        push_u32(buf, 2); // minor
        push_u32(buf, 2); // bone count

        auto add_bone = [&](const std::string& bname, float py, int32_t parent, uint32_t hash) {
            push_f32(buf, 0.0f); push_f32(buf, py); push_f32(buf, 0.0f);
            push_f32(buf, 0.0f); push_f32(buf, 0.0f); push_f32(buf, 0.0f); push_f32(buf, 1.0f);
            push_f32(buf, 1.0f); push_f32(buf, 1.0f); push_f32(buf, 1.0f);
            push_u32(buf, static_cast<uint32_t>(bname.size()));
            buf.insert(buf.end(), bname.begin(), bname.end());
            push_u32(buf, static_cast<uint32_t>(parent));
            push_u32(buf, hash);
            push_u32(buf, 0);
        };
        add_bone("b__ROOT__", 0.0f, -1, 0x1111u);
        add_bone("b__Spine0__", 1.05f, 0, 0x2222u);

        const std::string skel = "auRig";
        push_u32(buf, static_cast<uint32_t>(skel.size()));
        buf.insert(buf.end(), skel.begin(), skel.end());

        opents4::assets::DecodedRig rig;
        std::string err;
        if (!opents4::assets::decode_rig(buf, rig, err) ||
            rig.bones.size() != 2 || rig.skeleton_name != skel ||
            rig.bones[1].parent_index != 0 || !near(rig.bones[1].pos[1], 1.05f)) {
            std::cerr << "[FAIL] RIG v4 decode_rig failed: " << err << '\n';
            ++failures;
        }
    }

    return failures;
}
