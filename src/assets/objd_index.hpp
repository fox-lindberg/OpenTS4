// src/assets/objd_index.hpp
//
// Clean-room resolver mapping Sims 4 object definition GUIDs (OBJD 0xC0DB5AE7)
// through their Model property (0x8A85AFF3 -> VPXY 0xD3044521) to concrete
// 3D MODL (0x01D10F34) resource keys.

#pragma once

#include "assets/resourceman.hpp"
#include "core/hash.hpp"

#include <cstdint>
#include <span>
#include <string>

namespace opents4::assets {

constexpr uint32_t kResourceTypeObjd = 0xC0DB5AE7u;
constexpr uint32_t kResourceTypeVpxy = 0xD3044521u;
constexpr uint32_t kObjdKeyName      = 0xE7F07786u;
constexpr uint32_t kObjdKeyModel     = 0x8A85AFF3u;
constexpr uint32_t kObjdKeyModelMesh = 0x8D20ACC6u; // Real TS4 OBJD key holding MODL/MLOD TGI

struct ObjdSummary {
    uint64_t def_id = 0;
    std::string name;
    bool has_model_key = false;
    core::TgiKey model_key{};      // From 0x8A85AFF3 (RSLT / Model / VPXY)
    bool has_mesh_key = false;
    core::TgiKey mesh_key{};       // From 0x8D20ACC6 (MLOD / MODL)
};

// Parse Name and Model TGI key from a binary OBJD PropertyStream v2 resource.
[[nodiscard]] bool parse_objd_summary(
    uint64_t def_id,
    std::span<const uint8_t> objd_data,
    ObjdSummary& out,
    std::string& error
);

// Extract the first MODL (0x01D10F34) TGI reference from a VPXY RCOL payload.
[[nodiscard]] bool extract_modl_from_vpxy(
    std::span<const uint8_t> vpxy_data,
    core::TgiKey& out_modl_key,
    std::string& error
);

// Resolve an object definition GUID directly to a MODL TGI key across mounted
// simulation + client ResourceManagers.
[[nodiscard]] bool resolve_guid_to_modl(
    uint64_t def_id,
    const ResourceManager& sim_resman,
    const ResourceManager& client_resman,
    core::TgiKey& out_modl_key,
    std::string& out_name,
    std::string& error
);

} // namespace opents4::assets
