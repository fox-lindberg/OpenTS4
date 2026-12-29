// src/render/lot_asset_cache.cpp
//
// Implementation of the runtime OBJD -> VPXY -> MODL -> MATD -> DST GPU cache.

#include "render/lot_asset_cache.hpp"
#include "assets/casp.hpp"
#include "assets/dds.hpp"
#include "assets/geom.hpp"
#include "assets/matd.hpp"
#include "assets/mesh_rcol.hpp"
#include "assets/objd_index.hpp"
#include "assets/ldnb.hpp"
#include "assets/lrle.hpp"
#include "assets/rcol.hpp"
#include "assets/rle.hpp"
#include "assets/stbl.hpp"

#include <filesystem>
#include <iostream>

namespace opents4::render {

namespace {

inline uint64_t fold_tgi(const core::TgiKey& k) noexcept {
    uint64_t h = k.instance;
    h ^= (static_cast<uint64_t>(k.type) << 32) | k.group;
    h *= 0x9E3779B97F4A7C15ULL;
    return h;
}

void mount_matching(
    assets::ResourceManager& rm,
    const std::filesystem::path& dir,
    const std::string& prefix,
    int priority,
    size_t& mounted_count
) {
    std::error_code ec;
    if (!std::filesystem::is_directory(dir, ec)) return;
    for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
        if (!entry.is_regular_file()) continue;
        const std::string fn = entry.path().filename().string();
        if (fn.rfind(prefix, 0) == 0 && entry.path().extension() == ".package") {
            std::string err;
            if (rm.mount_package(entry.path(), priority, err)) {
                ++mounted_count;
            }
        }
    }
}

} // namespace

LotAssetCache::~LotAssetCache() = default;

bool LotAssetCache::mount_archives(
    const std::string& app_dir,
    const std::string& packs_dir,
    std::string& error
) {
    namespace fs = std::filesystem;
    const fs::path base(app_dir);
    const fs::path sim_dir = base / "Data" / "Simulation";
    const fs::path client_dir = base / "Data" / "Client";

    size_t sim_pkgs = 0;
    size_t client_pkgs = 0;

    mount_matching(sim_resman_, sim_dir, "SimulationFullBuild", 0, sim_pkgs);
    mount_matching(sim_resman_, sim_dir, "SimulationDeltaBuild", 10, sim_pkgs);
    mount_matching(client_resman_, client_dir, "ClientFullBuild", 0, client_pkgs);
    mount_matching(client_resman_, client_dir, "ClientDeltaBuild", 10, client_pkgs);

    if (!packs_dir.empty()) {
        std::error_code ec;
        const fs::path pdir(packs_dir);
        if (fs::is_directory(pdir, ec)) {
            for (const auto& sub : fs::directory_iterator(pdir, ec)) {
                if (!sub.is_directory()) continue;
                mount_matching(sim_resman_, sub.path(), "SimulationFullBuild", 20, sim_pkgs);
                mount_matching(sim_resman_, sub.path(), "SimulationDeltaBuild", 30, sim_pkgs);
                mount_matching(client_resman_, sub.path(), "ClientFullBuild", 20, client_pkgs);
                mount_matching(client_resman_, sub.path(), "ClientDeltaBuild", 30, client_pkgs);
            }
        }
    }

    if (client_pkgs == 0) {
        error = "No ClientFullBuild/ClientDeltaBuild packages found under " + client_dir.string();
        return false;
    }

    // Mount real UI.package assets (GFX screens + DDS sprites).
    const fs::path ui_pkg = client_dir / "UI.package";
    std::string uerr;
    if (fs::is_regular_file(ui_pkg)) {
        (void)ui_resman_.mount_package(ui_pkg, 0, uerr);
    }

    // Load real localized strings from Strings_ENG_US.package for loading tips (zero hardcoded text).
    const fs::path stbl_pkg_path = client_dir / "Strings_ENG_US.package";
    if (fs::is_regular_file(stbl_pkg_path)) {
        assets::DbpfPackage stbl_pkg;
        std::string serr;
        if (stbl_pkg.open(stbl_pkg_path, serr)) {
            for (const auto& e : stbl_pkg.entries()) {
                if (e.key.type != assets::kResourceTypeStbl) continue;
                std::vector<uint8_t> raw;
                assets::StringTable st;
                if (!stbl_pkg.read_entry(e, raw, serr) || !st.parse(raw, serr)) continue;
                for (const auto& [_, s] : st.entries()) {
                    if (stbl_tips_.size() >= 64) break;
                    if (s.size() >= 30 && s.size() <= 72 &&
                        s.find('{') == std::string::npos &&
                        s.find('<') == std::string::npos &&
                        s.find("Sim") != std::string::npos) {
                        stbl_tips_.push_back(s);
                    }
                }
            }
        }
    }

    mounted_ = true;
    std::cout << "[LotAssetCache] Mounted sim=" << sim_pkgs << " ("
              << sim_resman_.unique_resource_count() << " res), client=" << client_pkgs
              << " (" << client_resman_.unique_resource_count() << " res), ui="
              << ui_resman_.unique_resource_count() << " res, tips=" << stbl_tips_.size() << "\n";
    return true;
}

bool LotAssetCache::init_primitives(GpuRenderer& gpu, std::string& error) {
    // 1. Unit cube [-0.5..0.5, 0..1, -0.5..0.5] for unresolved placeholders & Sim fallback.
    const std::vector<core::Vec3> cube_pos = {
        // Front (+Z)
        {-0.5f, 0.0f,  0.5f}, { 0.5f, 0.0f,  0.5f}, { 0.5f, 1.0f,  0.5f}, {-0.5f, 1.0f,  0.5f},
        // Back (-Z)
        { 0.5f, 0.0f, -0.5f}, {-0.5f, 0.0f, -0.5f}, {-0.5f, 1.0f, -0.5f}, { 0.5f, 1.0f, -0.5f},
        // Right (+X)
        { 0.5f, 0.0f,  0.5f}, { 0.5f, 0.0f, -0.5f}, { 0.5f, 1.0f, -0.5f}, { 0.5f, 1.0f,  0.5f},
        // Left (-X)
        {-0.5f, 0.0f, -0.5f}, {-0.5f, 0.0f,  0.5f}, {-0.5f, 1.0f,  0.5f}, {-0.5f, 1.0f, -0.5f},
        // Top (+Y)
        {-0.5f, 1.0f,  0.5f}, { 0.5f, 1.0f,  0.5f}, { 0.5f, 1.0f, -0.5f}, {-0.5f, 1.0f, -0.5f},
        // Bottom (-Y)
        {-0.5f, 0.0f, -0.5f}, { 0.5f, 0.0f, -0.5f}, { 0.5f, 0.0f,  0.5f}, {-0.5f, 0.0f,  0.5f},
    };
    const std::vector<core::Vec2> cube_uv(cube_pos.size(), core::Vec2{0.0f, 0.0f});
    std::vector<uint32_t> cube_idx;
    cube_idx.reserve(36);
    for (uint32_t f = 0; f < 6; ++f) {
        const uint32_t b = f * 4;
        cube_idx.insert(cube_idx.end(), {b, b + 1, b + 2, b, b + 2, b + 3});
    }
    std::vector<GpuVertex> cube_verts;
    pack_gpu_vertices(cube_pos, cube_uv, cube_idx, cube_verts);
    if (!gpu.upload_mesh(cube_verts, cube_idx, fallback_cube_, error)) return false;

    // 2. Plumbob diamond (octahedron centered at y=0, height=0.7m).
    const std::vector<core::Vec3> pb_pos = {
        { 0.0f,  0.38f,  0.0f}, { 0.0f, -0.38f,  0.0f},
        { 0.20f, 0.0f,   0.0f}, {-0.20f, 0.0f,   0.0f},
        { 0.0f,  0.0f,   0.20f},{ 0.0f,  0.0f,  -0.20f},
    };
    const std::vector<uint32_t> pb_idx = {
        0, 2, 4,  0, 4, 3,  0, 3, 5,  0, 5, 2,
        1, 4, 2,  1, 3, 4,  1, 5, 3,  1, 2, 5,
    };
    const std::vector<core::Vec2> pb_uv(pb_pos.size(), core::Vec2{0.0f, 0.0f});
    std::vector<GpuVertex> pb_verts;
    pack_gpu_vertices(pb_pos, pb_uv, pb_idx, pb_verts);
    if (!gpu.upload_mesh(pb_verts, pb_idx, plumbob_, error)) return false;

    // 3. Large grass horizon plane at y=-0.02 so the house sits grounded under the sky.
    const float gs = 180.0f;
    const std::vector<core::Vec3> gp_pos = {
        {-gs, -0.02f, -gs}, { gs, -0.02f, -gs},
        { gs, -0.02f,  gs}, {-gs, -0.02f,  gs},
    };
    const std::vector<core::Vec2> gp_uv = {
        {0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f},
    };
    const std::vector<uint32_t> gp_idx = {0, 2, 1, 0, 3, 2};
    std::vector<GpuVertex> gp_verts;
    pack_gpu_vertices(gp_pos, gp_uv, gp_idx, gp_verts);
    return gpu.upload_mesh(gp_verts, gp_idx, ground_plane_, error);
}

void LotAssetCache::shutdown(GpuRenderer& gpu) noexcept {
    for (auto& [_, entry] : model_cache_) {
        for (auto& sm : entry.submeshes) {
            gpu.destroy_mesh(sm.mesh);
        }
    }
    model_cache_.clear();
    for (auto& [_, tex] : tex_cache_) {
        gpu.destroy_texture(tex);
    }
    tex_cache_.clear();
    for (auto& [_, cp] : casp_part_cache_) {
        gpu.destroy_mesh(cp.mesh);
    }
    casp_part_cache_.clear();
    gpu.destroy_mesh(fallback_cube_);
    gpu.destroy_mesh(sim_body_);
    has_sim_body_ = false;
    gpu.destroy_mesh(plumbob_);
    gpu.destroy_mesh(ground_plane_);
}

bool LotAssetCache::load_sim_body_geom(GpuRenderer& gpu) {
    if (has_sim_body_) return true;
    if (!mounted_) return false;

    std::string err;
    for (const auto& ck : client_resman_.keys_of_type(assets::kResourceTypeCasp)) {
        std::vector<uint8_t> craw;
        assets::DecodedCasp casp;
        if (!client_resman_.read(ck, craw, err) || !assets::decode_casp(craw, casp, err)) continue;
        if (casp.geom_refs.empty()) continue;
        // Prefer full-body CASP parts (ymBody / yfBody) so Sims render as real 3D humanoids.
        if (casp.part_name.find("Body_") == std::string::npos) continue;

        std::vector<uint8_t> graw;
        assets::DecodedGeom geom;
        if (!client_resman_.read(casp.geom_refs.front(), graw, err) ||
            !assets::decode_rcol_geom(graw, geom, err) ||
            geom.positions.size() < 200 || geom.indices.size() < 300) {
            continue;
        }

        std::vector<GpuVertex> verts;
        verts.resize(geom.positions.size());
        for (size_t i = 0; i < geom.positions.size(); ++i) {
            verts[i] = GpuVertex{
                geom.positions[i].x, geom.positions[i].y, geom.positions[i].z,
                geom.normals[i].x,   geom.normals[i].y,   geom.normals[i].z,
                geom.uvs[i].x,       geom.uvs[i].z,
            };
        }
        if (gpu.upload_mesh(verts, geom.indices, sim_body_, err)) {
            has_sim_body_ = true;
            std::cout << "[LotAssetCache] Loaded real CASP->GEOM Sim body: " << casp.part_name
                      << " (" << geom.positions.size() << " verts, "
                      << (geom.indices.size() / 3) << " tris)\n";
            return true;
        }
    }
    return false;
}

const CachedCaspPart* LotAssetCache::get_or_load_casp_part(GpuRenderer& gpu, uint64_t casp_id) {
    auto it = casp_part_cache_.find(casp_id);
    if (it != casp_part_cache_.end()) {
        return it->second.mesh.vbuf ? &it->second : nullptr;
    }

    CachedCaspPart part{};
    if (mounted_ && casp_id != 0) {
        std::string err;
        std::vector<uint8_t> craw;
        assets::DecodedCasp casp;
        // CASP parts live in ClientFullBuild/ClientDeltaBuild/DLC with group=0.
        const core::TgiKey ck{assets::kResourceTypeCasp, 0u, casp_id};
        if (client_resman_.read(ck, craw, err) &&
            assets::decode_casp(craw, casp, err) &&
            !casp.geom_refs.empty()) {
            // Pick LOD0 (the first/largest valid GEOM ref).
            std::vector<uint8_t> graw;
            assets::DecodedGeom best_geom;
            for (const auto& gk : casp.geom_refs) {
                assets::DecodedGeom g;
                if (client_resman_.read(gk, graw, err) &&
                    assets::decode_rcol_geom(graw, g, err) &&
                    g.positions.size() > best_geom.positions.size() &&
                    g.indices.size() >= 3) {
                    best_geom = std::move(g);
                    break; // LOD0 is listed first
                }
            }
            if (!best_geom.positions.empty()) {
                std::vector<GpuVertex> verts(best_geom.positions.size());
                for (size_t i = 0; i < best_geom.positions.size(); ++i) {
                    verts[i] = GpuVertex{
                        best_geom.positions[i].x, best_geom.positions[i].y, best_geom.positions[i].z,
                        best_geom.normals[i].x,   best_geom.normals[i].y,   best_geom.normals[i].z,
                        best_geom.uvs[i].x,       best_geom.uvs[i].z,
                    };
                }
                if (!gpu.upload_mesh(verts, best_geom.indices, part.mesh, err)) {
                    part.mesh = {};
                }
            }
            // Resolve first valid RLE2 diffuse texture referenced by this CASP part.
            if (part.mesh.vbuf) {
                for (const auto& rk : casp.rle2_refs) {
                    const GpuTexture* tex = get_or_load_texture(gpu, rk);
                    if (tex) {
                        part.texture = tex;
                        part.alpha_cutout = tex->has_alpha_cutout;
                        break;
                    }
                }
            }
        }
    }
    auto [ins, _] = casp_part_cache_.emplace(casp_id, part);
    return ins->second.mesh.vbuf ? &ins->second : nullptr;
}

const GpuMesh* LotAssetCache::get_or_load_casp_geom(GpuRenderer& gpu, uint64_t casp_id) {
    const CachedCaspPart* part = get_or_load_casp_part(gpu, casp_id);
    return part ? &part->mesh : nullptr;
}

const GpuTexture* LotAssetCache::get_or_load_texture(GpuRenderer& gpu, const core::TgiKey& key) {
    const uint64_t hk = fold_tgi(key);
    auto it = tex_cache_.find(hk);
    if (it != tex_cache_.end()) {
        return it->second.tex ? &it->second : nullptr;
    }

    GpuTexture gt{};
    std::vector<uint8_t> raw;
    std::string err;
    if (client_resman_.read(key, raw, err)) {
        if (key.type == assets::kResourceTypeRle2) {
            assets::Rle2Header rh;
            std::vector<uint8_t> rgba;
            if (assets::decode_rle2_rgba(raw, rh, rgba, err)) {
                bool has_alpha = false;
                for (size_t p = 3; p < rgba.size(); p += 4) {
                    if (rgba[p] < 128) { has_alpha = true; break; }
                }
                if (!gpu.upload_rgba_texture(rh.width, rh.height, rgba.data(), has_alpha, gt, err)) {
                    gt = {};
                }
            }
        } else if (key.type == assets::kResourceTypeLrle) {
            assets::LrleHeader lh;
            std::vector<uint8_t> rgba;
            if (assets::decode_lrle_rgba(raw, lh, rgba, err)) {
                bool has_alpha = false;
                for (size_t p = 3; p < rgba.size(); p += 4) {
                    if (rgba[p] < 128) { has_alpha = true; break; }
                }
                if (!gpu.upload_rgba_texture(lh.width, lh.height, rgba.data(), has_alpha, gt, err)) {
                    gt = {};
                }
            }
        } else {
            assets::DdsHeader dh;
            std::vector<uint8_t> rgba;
            if (assets::decode_dds_rgba(raw, dh, rgba, err)) {
                bool has_alpha = false;
                for (size_t p = 3; p < rgba.size(); p += 4) {
                    if (rgba[p] < 128) { has_alpha = true; break; }
                }
                if (!gpu.upload_rgba_texture(dh.width, dh.height, rgba.data(), has_alpha, gt, err)) {
                    gt = {};
                }
            }
        }
    }
    auto [ins, _] = tex_cache_.emplace(hk, gt);
    return ins->second.tex ? &ins->second : nullptr;
}

const CachedObjectModel& LotAssetCache::get_or_load(GpuRenderer& gpu, uint64_t def_id) {
    auto it = model_cache_.find(def_id);
    if (it != model_cache_.end()) {
        return it->second;
    }

    CachedObjectModel model{};
    if (!mounted_ || def_id == 0) {
        ++missed_count_;
        return model_cache_.emplace(def_id, std::move(model)).first->second;
    }

    core::TgiKey modl_key{};
    std::string err;
    if (!assets::resolve_guid_to_modl(def_id, sim_resman_, client_resman_, modl_key, model.name, err)) {
        if (missed_count_ < 8) {
            std::cout << "[LotAssetCache MISS] def_id=0x" << std::hex << def_id << std::dec
                      << " name='" << model.name << "' err='" << err << "'\n";
        }
        ++missed_count_;
        return model_cache_.emplace(def_id, std::move(model)).first->second;
    }

    std::vector<uint8_t> raw;
    assets::RcolFile rcol;
    std::vector<assets::DecodedMesh> subs;
    if (!client_resman_.read(modl_key, raw, err) ||
        !rcol.parse(raw, err) ||
        !assets::decode_rcol_submeshes(raw, subs, err) ||
        subs.empty()) {
        ++missed_count_;
        return model_cache_.emplace(def_id, std::move(model)).first->second;
    }

    for (const auto& dm : subs) {
        if (dm.positions.empty() || dm.indices.size() < 3) continue;
        // Skip untextured stride<=8 dropshadow proxy groups when real groups exist.
        if (dm.stride <= 8 && subs.size() > 1) continue;

        CachedSubmesh cs{};
        std::vector<GpuVertex> verts;
        pack_gpu_vertices(dm.positions, dm.uvs, dm.indices, verts);
        if (!gpu.upload_mesh(verts, dm.indices, cs.mesh, err)) continue;

        if (dm.matd_chunk_index >= 0 &&
            static_cast<size_t>(dm.matd_chunk_index) < rcol.chunks().size()) {
            const auto& mch = rcol.chunks()[static_cast<size_t>(dm.matd_chunk_index)];
            assets::DecodedMatd md;
            if (assets::decode_matd_chunk(
                    std::span<const uint8_t>(raw).subspan(mch.position, mch.length),
                    rcol.external_refs(), md, err)) {
                if (md.has_diffuse_color &&
                    (md.diffuse_color.x > 0.02f || md.diffuse_color.y > 0.02f || md.diffuse_color.z > 0.02f)) {
                    cs.tint = md.diffuse_color;
                }
                if (md.has_diffuse_map) {
                    const GpuTexture* tex = get_or_load_texture(gpu, md.diffuse_key);
                    if (tex) {
                        cs.texture = tex;
                        cs.tint = {1.0f, 1.0f, 1.0f};
                        cs.alpha_cutout = tex->has_alpha_cutout;
                    }
                }
                if (md.has_normal_map) {
                    cs.normal_texture = get_or_load_texture(gpu, md.normal_key);
                }
                if (md.has_specular_map) {
                    cs.specular_texture = get_or_load_texture(gpu, md.specular_key);
                }
            }
        }
        model.submeshes.push_back(std::move(cs));
    }

    if (!model.submeshes.empty()) {
        model.resolved = true;
        ++resolved_count_;
    } else {
        ++missed_count_;
    }
    return model_cache_.emplace(def_id, std::move(model)).first->second;
}

} // namespace opents4::render
