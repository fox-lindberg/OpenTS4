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

inline uint64_t read_u64_le(const uint8_t* ptr) noexcept {
    return static_cast<uint64_t>(read_u32_le(ptr))
         | (static_cast<uint64_t>(read_u32_le(ptr + 4)) << 32);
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
        } else if (key == kObjdKeyModel && static_cast<size_t>(off) + 20 <= objd_data.size()) {
            const uint32_t u32_count = read_u32_le(objd_data.data() + off);
            if (u32_count >= 4) {
                const uint8_t* kp = objd_data.data() + off + 4;
                const uint64_t inst = read_u64_le(kp + 0);
                const uint32_t type = read_u32_le(kp + 8);
                const uint32_t group = read_u32_le(kp + 12);
                if (inst != 0 && type != 0) {
                    out.model_key = {type, group, inst};
                    out.has_model_key = true;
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
    if (!summary.has_model_key) {
        error = "OBJD has no Model key";
        return false;
    }
    if (summary.model_key.type == kResourceTypeModl) {
        out_modl_key = summary.model_key;
        return true;
    }
    if (summary.model_key.type == kResourceTypeVpxy) {
        std::vector<uint8_t> vpxy_raw;
        if (!client_resman.read(summary.model_key, vpxy_raw, error) &&
            !sim_resman.read(summary.model_key, vpxy_raw, error)) {
            return false;
        }
        return extract_modl_from_vpxy(vpxy_raw, out_modl_key, error);
    }

    error = "OBJD Model key is neither VPXY nor MODL";
    return false;
}

} // namespace opents4::assets
