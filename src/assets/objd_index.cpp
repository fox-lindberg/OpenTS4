// src/assets/objd_index.cpp
//
// Implementation of the clean-room OBJD -> VPXY -> MODL TGI resolver.

#include "assets/objd_index.hpp"
#include "assets/mesh_rcol.hpp"
#include "assets/rcol.hpp"

namespace opents4::assets {

namespace {

inline uint16_t read_u16_le(const uint8_t* ptr) noexcept {
    return static_cast<uint16_t>(ptr[0]) | (static_cast<uint16_t>(ptr[1]) << 8);
}

inline uint32_t read_u32_le(const uint8_t* ptr) noexcept {
    return static_cast<uint32_t>(ptr[0])
         | (static_cast<uint32_t>(ptr[1]) << 8)
         | (static_cast<uint32_t>(ptr[2]) << 16)
         | (static_cast<uint32_t>(ptr[3]) << 24);
}

} // namespace

bool parse_objd_summary(
    uint64_t def_id,
    std::span<const uint8_t> objd_data,
    ObjdSummary& out,
    std::string& error
) {
    out = {};
    out.def_id = def_id;
    if (objd_data.size() < 8) {
        error = "OBJD payload too small";
        return false;
    }

    const uint32_t table_off = read_u32_le(objd_data.data() + 2);
    if (table_off < 6 || static_cast<size_t>(table_off) + 2 > objd_data.size()) {
        error = "OBJD PropertyStream table offset out of bounds";
        return false;
    }
    const uint16_t count = read_u16_le(objd_data.data() + table_off);
    const size_t table_end = static_cast<size_t>(table_off) + 2 + static_cast<size_t>(count) * 8;
    if (table_end > objd_data.size()) {
        error = "OBJD PropertyStream table truncated";
        return false;
    }

    for (uint16_t i = 0; i < count; ++i) {
        const uint8_t* ep = objd_data.data() + table_off + 2 + static_cast<size_t>(i) * 8;
        const uint32_t key = read_u32_le(ep + 0);
        const uint32_t off = read_u32_le(ep + 4);

        if (key == kObjdKeyName && static_cast<size_t>(off) + 4 <= objd_data.size()) {
            const uint32_t slen = read_u32_le(objd_data.data() + off);
            if (static_cast<size_t>(off) + 4 + slen <= objd_data.size()) {
                out.name.assign(reinterpret_cast<const char*>(objd_data.data() + off + 4), slen);
            }
        } else if ((key == kObjdKeyModel || key == kObjdKeyModelMesh) &&
                   static_cast<size_t>(off) + 20 <= objd_data.size()) {
            const uint32_t u32_count = read_u32_le(objd_data.data() + off);
            if (u32_count >= 4) {
                const uint8_t* kp = objd_data.data() + off + 4;
                // Binary TS4 OBJD PropertyStream stores ResourceKey as (u32 inst_hi, u32 inst_lo, u32 type, u32 group).
                const uint32_t inst_hi = read_u32_le(kp + 0);
                const uint32_t inst_lo = read_u32_le(kp + 4);
                const uint64_t inst = (static_cast<uint64_t>(inst_hi) << 32) | inst_lo;
                const uint32_t type = read_u32_le(kp + 8);
                const uint32_t group = read_u32_le(kp + 12);
                if (inst != 0 && type != 0) {
                    if (key == kObjdKeyModel) {
                        out.model_key = {type, group, inst};
                        out.has_model_key = true;
                    } else {
                        out.mesh_key = {type, group, inst};
                        out.has_mesh_key = true;
                    }
                }
            }
        }
    }
    return true;
}

bool extract_modl_from_vpxy(
    std::span<const uint8_t> vpxy_data,
    core::TgiKey& out_modl_key,
    std::string& error
) {
    RcolFile rcol;
    if (!rcol.parse(vpxy_data, error)) {
        return false;
    }
    for (const auto& er : rcol.external_refs()) {
        if (er.type == kResourceTypeModl && er.instance != 0) {
            out_modl_key = er;
            return true;
        }
    }
    error = "No MODL external reference found in VPXY";
    return false;
}

bool resolve_guid_to_modl(
    uint64_t def_id,
    const ResourceManager& sim_resman,
    const ResourceManager& client_resman,
    core::TgiKey& out_modl_key,
    std::string& out_name,
    std::string& error
) {
    const core::TgiKey objd_key{kResourceTypeObjd, 0, def_id};
    std::vector<uint8_t> objd_raw;
    if (!sim_resman.read(objd_key, objd_raw, error) &&
        !client_resman.read(objd_key, objd_raw, error)) {
        return false;
    }

    ObjdSummary summary;
    if (!parse_objd_summary(def_id, objd_raw, summary, error)) {
        return false;
    }
    out_name = summary.name;

    auto exists_in = [&](const core::TgiKey& k) -> bool {
        return client_resman.find(k) != nullptr || sim_resman.find(k) != nullptr;
    };

    // 1. Prefer the direct MLOD/MODL key from OBJD 0x8D20ACC6 (or paired MODL sharing the instance ID).
    if (summary.has_mesh_key) {
        const core::TgiKey modl_same{kResourceTypeModl, summary.mesh_key.group, summary.mesh_key.instance};
        if (exists_in(modl_same)) {
            out_modl_key = modl_same;
            return true;
        }
        const core::TgiKey modl_g0{kResourceTypeModl, 0, summary.mesh_key.instance};
        if (exists_in(modl_g0)) {
            out_modl_key = modl_g0;
            return true;
        }
        if (exists_in(summary.mesh_key)) {
            out_modl_key = summary.mesh_key;
            return true;
        }
        const core::TgiKey mlod_g0{kResourceTypeMlod, 0, summary.mesh_key.instance};
        if (exists_in(mlod_g0)) {
            out_modl_key = mlod_g0;
            return true;
        }
    }

    // 2. Fallback: check MODL/MLOD sharing the 0x8A85AFF3 instance ID.
    if (summary.has_model_key) {
        const core::TgiKey modl_same{kResourceTypeModl, summary.model_key.group, summary.model_key.instance};
        if (exists_in(modl_same)) {
            out_modl_key = modl_same;
            return true;
        }
        const core::TgiKey modl_g0{kResourceTypeModl, 0, summary.model_key.instance};
        if (exists_in(modl_g0)) {
            out_modl_key = modl_g0;
            return true;
        }
        const core::TgiKey mlod_same{kResourceTypeMlod, summary.model_key.group, summary.model_key.instance};
        if (exists_in(mlod_same)) {
            out_modl_key = mlod_same;
            return true;
        }
        const core::TgiKey mlod_g0{kResourceTypeMlod, 0, summary.model_key.instance};
        if (exists_in(mlod_g0)) {
            out_modl_key = mlod_g0;
            return true;
        }
        if (summary.model_key.type == kResourceTypeVpxy) {
            std::vector<uint8_t> vpxy_raw;
            if (client_resman.read(summary.model_key, vpxy_raw, error) ||
                sim_resman.read(summary.model_key, vpxy_raw, error)) {
                return extract_modl_from_vpxy(vpxy_raw, out_modl_key, error);
            }
        }
    }

    error = "OBJD has no resolvable MODL/MLOD key";
    return false;
}

} // namespace opents4::assets
