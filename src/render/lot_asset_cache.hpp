// src/render/lot_asset_cache.hpp
//
// Runtime asset bridge that mounts user-owned TS4 Simulation & Client DBPF
// archives (plus optional DLC packs), resolves object definition GUIDs through
// OBJD -> VPXY -> MODL -> MATD -> DST, and caches uploaded Metal GPU meshes
// and textures so hundreds of placed lot objects render at locked 60-120fps.

#pragma once

#include "assets/resourceman.hpp"
#include "core/hash.hpp"
#include "core/math.hpp"
#include "render/gpu_renderer.hpp"

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace opents4::render {

struct CachedSubmesh {
    GpuMesh mesh{};
    const GpuTexture* texture = nullptr;          // Owned by LotAssetCache::tex_cache_
    const GpuTexture* normal_texture = nullptr;   // Optional MATD normal map
    const GpuTexture* specular_texture = nullptr; // Optional MATD specular map
    core::Vec3 tint{0.78f, 0.80f, 0.84f};
    bool alpha_cutout = false;
};

struct CachedCaspPart {
    GpuMesh mesh{};
    const GpuTexture* texture = nullptr; // Owned by LotAssetCache::tex_cache_
    bool alpha_cutout = false;
};

struct CachedObjectModel {
    bool resolved = false;
    std::string name;
    std::vector<CachedSubmesh> submeshes;
};

class LotAssetCache {
public:
    LotAssetCache() = default;
    ~LotAssetCache();

    LotAssetCache(const LotAssetCache&) = delete;
    LotAssetCache& operator=(const LotAssetCache&) = delete;

    // Mount Simulation + Client Full/Delta packages (and optional DLC packs dir).
    [[nodiscard]] bool mount_archives(
        const std::string& app_dir,
        const std::string& packs_dir,
        std::string& error
    );

    // Initialize shared procedural meshes (fallback cube, plumbob, grass plane).
    [[nodiscard]] bool init_primitives(GpuRenderer& gpu, std::string& error);

    // Release all cached GPU meshes and textures.
    void shutdown(GpuRenderer& gpu) noexcept;

    // Load a real full-body CASP -> GEOM Sim mesh from mounted Client archives.
    [[nodiscard]] bool load_sim_body_geom(GpuRenderer& gpu);

    // Lazily decode & cache a single Sim CASP part ID -> LOD0 GEOM + RLE2 texture.
    [[nodiscard]] const CachedCaspPart* get_or_load_casp_part(GpuRenderer& gpu, uint64_t casp_id);

    // Convenience wrapper returning just the cached GPU mesh for a CASP part ID.
    [[nodiscard]] const GpuMesh* get_or_load_casp_geom(GpuRenderer& gpu, uint64_t casp_id);

    // Look up or lazily decode+upload a placed object definition GUID.
    [[nodiscard]] const CachedObjectModel& get_or_load(GpuRenderer& gpu, uint64_t def_id);

    [[nodiscard]] const GpuMesh& fallback_cube() const noexcept { return fallback_cube_; }
    [[nodiscard]] const GpuMesh& sim_body_mesh() const noexcept { return has_sim_body_ ? sim_body_ : fallback_cube_; }
    [[nodiscard]] bool has_real_sim_body() const noexcept { return has_sim_body_; }
    [[nodiscard]] const GpuMesh& plumbob_mesh() const noexcept { return plumbob_; }
    [[nodiscard]] const GpuMesh& ground_plane() const noexcept { return ground_plane_; }

    [[nodiscard]] bool mounted() const noexcept { return mounted_; }
    [[nodiscard]] size_t resolved_count() const noexcept { return resolved_count_; }
    [[nodiscard]] size_t missed_count() const noexcept { return missed_count_; }
    [[nodiscard]] size_t texture_count() const noexcept { return tex_cache_.size(); }
    [[nodiscard]] size_t ui_resource_count() const noexcept { return ui_resman_.unique_resource_count(); }
    [[nodiscard]] const std::vector<std::string>& stbl_tips() const noexcept { return stbl_tips_; }

private:
    const GpuTexture* get_or_load_texture(GpuRenderer& gpu, const core::TgiKey& key);

    assets::ResourceManager sim_resman_;
    assets::ResourceManager client_resman_;
    assets::ResourceManager ui_resman_;
    std::vector<std::string> stbl_tips_;
    bool mounted_ = false;
    size_t resolved_count_ = 0;
    size_t missed_count_ = 0;

    std::unordered_map<uint64_t, CachedObjectModel> model_cache_;
    std::unordered_map<uint64_t, GpuTexture> tex_cache_; // keyed by folded TGI hash
    std::unordered_map<uint64_t, CachedCaspPart> casp_part_cache_; // keyed by CASP instance ID

    GpuMesh fallback_cube_{};
    GpuMesh sim_body_{};
    bool has_sim_body_ = false;
    GpuMesh plumbob_{};
    GpuMesh ground_plane_{};
};

} // namespace opents4::render
