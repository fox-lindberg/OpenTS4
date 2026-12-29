// tools/opents4_viewer/save_lot_loader.cpp
//
// Implementation of the standalone read-only .save lot loader.

#include "save_lot_loader.hpp"

#include "assets/dbpf.hpp"
#include "assets/ldnb.hpp"
#include "protocol/proto_wire.hpp"

#include <cmath>
#include <cstring>

namespace opents4::viewer {

namespace {

inline float f32_from_bits(uint32_t bits) noexcept {
    float v = 0.0f;
    std::memcpy(&v, &bits, sizeof(v));
    return v;
}

void parse_zone_objects(
    const std::vector<uint8_t>& zraw,
    std::vector<protocol::LiveObjectInfo>& out_objs,
    float& out_cx,
    float& out_cz
) {
    out_objs.clear();
    double sum_x = 0.0, sum_z = 0.0;
    protocol::ProtoReader zr(zraw);
    protocol::ProtoField zf;
    std::string perr;

    while (zr.read_next(zf, perr)) {
        if (zf.field_number != 3) continue; // ZoneObjectData.objects (ObjectList)
        protocol::ProtoReader lr(zf.bytes);
        protocol::ProtoField lf;
        while (lr.read_next(lf, perr)) {
            if (lf.field_number != 1) continue; // ObjectList.objects (ObjectData)
            protocol::LiveObjectInfo obj{};
            bool has_pos = false;
            protocol::ProtoReader ordr(lf.bytes);
            protocol::ProtoField of;
            while (ordr.read_next(of, perr)) {
                if (of.field_number == 1) obj.id = of.varint_value;
                else if (of.field_number == 9) obj.level = static_cast<int>(static_cast<int64_t>(of.varint_value));
                else if (of.field_number == 10) obj.scale = f32_from_bits(of.fixed32_value);
                else if (of.field_number == 21) obj.material_variant = static_cast<uint32_t>(of.varint_value);
                else if (of.field_number == 25) obj.geometry_state = static_cast<uint32_t>(of.varint_value);
                else if (of.field_number == 30) obj.guid = of.varint_value;
                else if (of.field_number == 5) {
                    // Transform: nested Vector3 (f1) or flat fixed32 fields (f1..f3 pos, f4..f7 quat).
                    protocol::ProtoReader tr(of.bytes);
                    protocol::ProtoField tf;
                    while (tr.read_next(tf, perr)) {
                        if (tf.field_number == 1 && !tf.bytes.empty()) {
                            protocol::ProtoReader vr(tf.bytes);
                            protocol::ProtoField vf;
                            while (vr.read_next(vf, perr)) {
                                if (vf.field_number == 1) { obj.x = f32_from_bits(vf.fixed32_value); has_pos = true; }
                                else if (vf.field_number == 2) obj.y = f32_from_bits(vf.fixed32_value);
                                else if (vf.field_number == 3) obj.z = f32_from_bits(vf.fixed32_value);
                            }
                        } else if (tf.wire_type == protocol::WireType::Fixed32) {
                            if (tf.field_number == 1) { obj.x = f32_from_bits(tf.fixed32_value); has_pos = true; }
                            else if (tf.field_number == 2) obj.y = f32_from_bits(tf.fixed32_value);
                            else if (tf.field_number == 3) obj.z = f32_from_bits(tf.fixed32_value);
                            else if (tf.field_number == 4) obj.qx = f32_from_bits(tf.fixed32_value);
                            else if (tf.field_number == 5) obj.qy = f32_from_bits(tf.fixed32_value);
                            else if (tf.field_number == 6) obj.qz = f32_from_bits(tf.fixed32_value);
                            else if (tf.field_number == 7) obj.qw = f32_from_bits(tf.fixed32_value);
                        }
                    }
                }
            }
            if (has_pos && obj.guid != 0 &&
                std::isfinite(obj.x) && std::isfinite(obj.y) && std::isfinite(obj.z) &&
                std::abs(obj.x) < 2000.0f && std::abs(obj.z) < 2000.0f) {
                sum_x += obj.x;
                sum_z += obj.z;
                out_objs.push_back(obj);
                if (out_objs.size() >= 800) break;
            }
        }
        if (out_objs.size() >= 800) break;
    }

    if (!out_objs.empty()) {
        out_cx = static_cast<float>(sum_x / static_cast<double>(out_objs.size()));
        out_cz = static_cast<float>(sum_z / static_cast<double>(out_objs.size()));
    } else {
        out_cx = 0.0f;
        out_cz = 0.0f;
    }
}

} // namespace

LoadedSaveLot load_lot_from_save(const std::string& save_path, uint64_t target_zone_id) {
    LoadedSaveLot out{};
    assets::DbpfPackage spkg;
    if (!spkg.open(save_path, out.error)) {
        return out;
    }

    const assets::DbpfEntry* exact_zone = nullptr;
    const assets::DbpfEntry* best_walled = nullptr;
    size_t best_wall_bytes = 0;
    const assets::DbpfEntry* best_zone = nullptr;
    for (const auto& e : spkg.entries()) {
        if (e.key.type != 0x00000006u) continue; // ZoneObjectData
        if (target_zone_id != 0 && e.key.instance == target_zone_id) {
            exact_zone = &e;
            break;
        }
        if (!best_zone || e.mem_size > best_zone->mem_size) {
            best_zone = &e;
        }
        // When auto-picking a lot, prefer a populated zone that actually has WallGraph edges.
        if (target_zone_id == 0 && e.mem_size >= 150000u) {
            std::vector<uint8_t> cand_raw;
            std::string cerr;
            if (spkg.read_entry(e, cand_raw, cerr)) {
                protocol::ProtoReader cr(cand_raw);
                protocol::ProtoField cf;
                while (cr.read_next(cf, cerr)) {
                    if (cf.field_number != 2) continue;
                    assets::LdnbArchive ld;
                    if (assets::parse_ldnb(cf.bytes, ld, cerr)) {
                        const auto* wg_sec = ld.find_section(assets::kLdnbKeyWallGraph);
                        if (wg_sec && wg_sec->length > 200u && wg_sec->length > best_wall_bytes) {
                            best_wall_bytes = wg_sec->length;
                            best_walled = &e;
                        }
                    }
                    break;
                }
            }
        }
    }
    const assets::DbpfEntry* chosen = exact_zone ? exact_zone : (best_walled ? best_walled : best_zone);
    if (!chosen) {
        out.error = "No ZoneObjectData (0x00000006) entries found in save";
        return out;
    }

    std::vector<uint8_t> zraw;
    if (!spkg.read_entry(*chosen, zraw, out.error)) {
        return out;
    }
    out.zone_id = chosen->key.instance;

    // 1. Extract placed objects and compute world bounds.
    parse_zone_objects(zraw, out.objects, out.center_x, out.center_z);
    if (!out.objects.empty()) {
        out.obj_min_x = out.obj_max_x = out.objects[0].x;
        out.obj_min_z = out.obj_max_z = out.objects[0].z;
        for (const auto& o : out.objects) {
            if (o.x < out.obj_min_x) out.obj_min_x = o.x;
            if (o.x > out.obj_max_x) out.obj_max_x = o.x;
            if (o.z < out.obj_min_z) out.obj_min_z = o.z;
            if (o.z > out.obj_max_z) out.obj_max_z = o.z;
        }
    }

    // 2. Extract and parse LDNB v3 architecture blob (field 2).
    std::vector<uint8_t> abytes;
    protocol::ProtoReader zr(zraw);
    protocol::ProtoField zf;
    std::string perr;
    while (zr.read_next(zf, perr)) {
        if (zf.field_number == 2) {
            abytes.assign(zf.bytes.begin(), zf.bytes.end());
            break;
        }
    }

    if (!abytes.empty()) {
        assets::LdnbArchive ldnb;
        assets::LdnbFloorDims dims;
        std::string lerr;
        if (assets::parse_ldnb(abytes, ldnb, lerr) &&
            assets::parse_ldnb_floor_dims(ldnb, abytes, dims)) {
            out.width = dims.width;
            out.depth = dims.depth;
            out.num_levels = dims.num_levels;

            std::vector<assets::LdnbFloorPatternEntry> fpm;
            assets::LdnbFloorPatternLayer fpl;
            assets::LdnbFloorElevationLayer fel;
            assets::LdnbWallGraph wg;
            const bool has_fpm = assets::parse_ldnb_floor_pattern_map(ldnb, abytes, fpm, lerr);
            const bool has_fpl = assets::parse_ldnb_floor_pattern_layer(ldnb, abytes, dims, fpl, lerr);
            const bool has_fel = assets::parse_ldnb_floor_elevation_layer(ldnb, abytes, fel, lerr);
            const bool has_wg  = assets::parse_ldnb_wall_graph(ldnb, abytes, wg, lerr);

            if (has_fpm) out.pattern_count = fpm.size();
            if (const auto* vsec = ldnb.find_section(assets::kLdnbKeyVenue)) {
                const auto vs = ldnb.slice(abytes, *vsec);
                if (vs.size() >= 8) {
                    std::memcpy(&out.venue_id, vs.data() + 4, 4); // u32 version @0, u32 venue_id @4
                }
            }
            if (has_fel) {
                out.elev_valid = fel.valid_count;
                out.elev_nan = fel.nan_count;
            }
            assets::build_architecture_from_ldnb(
                dims,
                has_fpl ? &fpl : nullptr,
                has_wg ? &wg : nullptr,
                out.architecture);
            out.floor_tris = out.architecture.floors.size() * 2u;
            out.wall_tris = out.architecture.walls.size() * 10u;
        }
    }

    // 3. Extract real household Simoleons & name from SaveGameData (0x0000000D, field 5 = HouseholdData).
    for (const auto& e : spkg.entries()) {
        if (e.key.type != 0x0000000Du) continue;
        std::vector<uint8_t> sraw;
        std::string serr;
        if (!spkg.read_entry(e, sraw, serr)) break;
        protocol::ProtoReader sr(sraw);
        protocol::ProtoField sf;
        int64_t best_money = 0;
        std::string best_name;
        bool matched_zone = false;
        while (sr.read_next(sf, serr)) {
            if (sf.field_number != 5 || sf.wire_type != protocol::WireType::LengthDelimited) continue;
            protocol::ProtoReader hr(sf.bytes);
            protocol::ProtoField hf;
            uint64_t home_zone = 0;
            int64_t money = 0;
            std::string name;
            while (hr.read_next(hf, serr)) {
                if (hf.field_number == 3 && hf.wire_type == protocol::WireType::LengthDelimited) {
                    name.assign(reinterpret_cast<const char*>(hf.bytes.data()), hf.bytes.size());
                } else if (hf.field_number == 4 && hf.wire_type == protocol::WireType::Fixed64) {
                    home_zone = hf.fixed64_value;
                } else if (hf.field_number == 5 && hf.wire_type == protocol::WireType::Varint) {
                    money = static_cast<int64_t>(hf.varint_value);
                }
            }
            if (home_zone != 0 && home_zone == out.zone_id) {
                out.funds = money;
                out.household_name = std::move(name);
                matched_zone = true;
                break;
            }
            if (!name.empty() && money > best_money) {
                best_money = money;
                best_name = std::move(name);
            }
        }
        if (!matched_zone && best_money > 0) {
            out.funds = best_money;
            out.household_name = std::move(best_name);
        }
        break;
    }

    out.ok = !out.objects.empty() || !out.architecture.floors.empty() || !out.architecture.walls.empty();
    if (!out.ok && out.error.empty()) {
        out.error = "Selected save zone contained no renderable lot data";
    }
    return out;
}

} // namespace opents4::viewer
