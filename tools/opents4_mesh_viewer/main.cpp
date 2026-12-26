// tools/opents4_mesh_viewer/main.cpp
//
// Hardware-accelerated SDL_GPU (Metal) 3D viewer for REAL Maxis MODL/MLOD/VBUF/IBUF
// objects read directly from user-owned ClientFullBuild*.package archives.
// Controls:
//   Left-drag    : orbit camera
//   Scroll       : zoom in/out
//   Left / Right : previous / next real Maxis 3D object
//   W            : toggle wireframe overlay
//   B            : toggle backface culling
//   T            : toggle MATD/DST diffuse texture
//   A            : toggle alpha cutout (for foliage/plants)
//   M            : cycle MATD material swatches on current object
//   G            : cycle submesh group isolation
//   S            : toggle auto-orbit spin
//   --client-dir : Data/Client folder to resolve DST textures across ClientFullBuild*.package
//   --summary    : headless verify decoding sample real MODLs and exit
//   Esc / Q      : quit

#include "assets/dbpf.hpp"
#include "assets/dds.hpp"
#include "assets/matd.hpp"
#include "assets/mesh_rcol.hpp"
#include "assets/rcol.hpp"
#include "assets/resourceman.hpp"
#include "render/camera.hpp"
#include "render/gpu_renderer.hpp"
#include "render/shaded_mesh.hpp"

#include <SDL3/SDL.h>

#include <cstdint>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

namespace {

// Upload a DecodedMesh into GPU vertex/index buffers.
bool upload_decoded_mesh(
    opents4::render::GpuRenderer& gpu,
    const opents4::assets::DecodedMesh& dm,
    opents4::render::GpuMesh& out_mesh,
    std::string& err
) {
    std::vector<opents4::render::GpuVertex> verts;
    opents4::render::pack_gpu_vertices(dm.positions, dm.uvs, dm.indices, verts);
    return gpu.upload_mesh(verts, dm.indices, out_mesh, err);
}

} // namespace

int main(int argc, char** argv) {
    std::string pkg_path;
    std::string client_dir;
    bool summary_only = false;
    int dump_count = 0;

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--pkg" && i + 1 < argc) {
            pkg_path = argv[++i];
        } else if (arg == "--client-dir" && i + 1 < argc) {
            client_dir = argv[++i];
        } else if (arg == "--summary") {
            summary_only = true;
        } else if (arg == "--dump" && i + 1 < argc) {
            dump_count = std::stoi(argv[++i]);
        }
    }

    if (pkg_path.empty()) {
        std::cerr << "Usage: " << argv[0] << " --pkg <.../ClientFullBuild0.package> [--client-dir <.../Data/Client>] [--summary]\n";
        return 1;
    }

    opents4::assets::DbpfPackage pkg;
    std::string err;
    if (!pkg.open(pkg_path, err)) {
        std::cerr << "Failed opening package: " << err << '\n';
        return 2;
    }

    std::vector<const opents4::assets::DbpfEntry*> candidates;
    for (const auto& e : pkg.entries()) {
        if (e.key.type == opents4::assets::kResourceTypeModl && e.mem_size > 1500 && e.mem_size < 120000) {
            candidates.push_back(&e);
            if (candidates.size() >= 300) break;
        }
    }

    if (dump_count > 0) {
        for (int ci = 0; ci < dump_count && ci < static_cast<int>(candidates.size()); ++ci) {
            std::vector<uint8_t> raw;
            std::string re;
            opents4::assets::RcolFile rcol;
            if (!pkg.read_entry(*candidates[ci], raw, re) || !rcol.parse(raw, re)) continue;
            std::cout << "=== MODL [" << ci << "] inst=0x" << std::hex << candidates[ci]->key.instance
                      << std::dec << " ext_refs=" << rcol.external_refs().size() << " ===\n";
            for (size_t k = 0; k < rcol.chunks().size(); ++k) {
                const auto& ch = rcol.chunks()[k];
                std::cout << "  chunk[" << k << "] " << ch.tag_string()
                          << " v=" << ch.version << " len=" << ch.length << '\n';
            }
        }
        return 0;
    }

    std::vector<std::pair<const opents4::assets::DbpfEntry*, opents4::assets::DecodedMesh>> decoded;
    for (const auto* e : candidates) {
        std::vector<uint8_t> raw;
        opents4::assets::DecodedMesh mesh;
        std::string me;
        if (pkg.read_entry(*e, raw, me) && opents4::assets::decode_rcol_mesh(raw, mesh, me)) {
            decoded.emplace_back(e, std::move(mesh));
        }
    }

    std::cout << "Client package: " << pkg.path().filename().string()
              << " | sampled " << candidates.size() << " MODLs -> decoded "
              << decoded.size() << " real 3D meshes\n";

    if (summary_only || decoded.empty()) {
        if (!decoded.empty()) {
            const auto& m = decoded.front().second;
            std::cout << "  Sample mesh: " << m.positions.size() << " verts, "
                      << (m.indices.size() / 3) << " tris, radius=" << m.radius << '\n';
        }
        return decoded.empty() ? 3 : 0;
    }

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::cerr << "SDL_Init failed: " << SDL_GetError() << '\n';
        return 4;
    }

    SDL_Window* window = SDL_CreateWindow(
        "OpenTS4 Metal Mesh Viewer", 1280, 860,
        SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if (!window) {
        std::cerr << "SDL_CreateWindow failed: " << SDL_GetError() << '\n';
        SDL_Quit();
        return 4;
    }

    opents4::render::GpuRenderer gpu;
    if (!gpu.init(window, err)) {
        std::cerr << "GpuRenderer init failed: " << err << '\n';
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 4;
    }

    // Optional ResourceManager over Data/Client/ClientFullBuild*.package for real DST textures.
    opents4::assets::ResourceManager resman;
    bool has_client_resman = false;
    if (!client_dir.empty()) {
        size_t mounted = 0;
        for (const auto& entry : std::filesystem::directory_iterator(client_dir)) {
            if (!entry.is_regular_file()) continue;
            const std::string fn = entry.path().filename().string();
            if (fn.rfind("ClientFullBuild", 0) == 0 && entry.path().extension() == ".package") {
                std::string me;
                if (resman.mount_package(entry.path(), 0, me)) ++mounted;
            }
        }
        has_client_resman = (mounted > 0);
        std::cout << "Mounted " << mounted << " ClientFullBuild packages ("
                  << resman.unique_resource_count() << " unique resources)\n";
        std::erase_if(decoded, [](const auto& item) {
            return item.second.stride <= 8 || item.second.uvs.empty();
        });
        std::cout << "Filtered to " << decoded.size() << " textured VRTF meshes (stride > 8)\n";
        if (decoded.empty()) {
            gpu.shutdown();
            SDL_DestroyWindow(window);
            SDL_Quit();
            return 3;
        }
    }

    struct SubmeshGpu {
        opents4::render::GpuMesh mesh{};
        opents4::render::GpuTexture tex{};
        opents4::core::Vec3 tint{0.72f, 0.82f, 0.92f};
        bool has_tex = false;
    };

    size_t idx = 0;
    size_t mat_idx = 0;
    std::vector<opents4::assets::DecodedMatd> current_matds;
    std::vector<SubmeshGpu> current_submeshes;
    opents4::render::GpuMesh active_mesh{};
    opents4::render::GpuTexture active_tex{};
    bool active_has_tex = false;
    opents4::core::Vec3 active_tint{0.72f, 0.82f, 0.92f};
    std::string active_mat_info = "default";
    opents4::render::OrbitCamera cam;
    bool alpha_cutout = true;
    bool show_wire = false;
    bool use_textures = true;
    bool auto_spin = true;
    bool cull_backfaces = false;
    int submesh_filter = -1;

    auto release_current_gpu = [&]() {
        for (auto& s : current_submeshes) {
            gpu.destroy_mesh(s.mesh);
            gpu.destroy_texture(s.tex);
        }
        current_submeshes.clear();
        gpu.destroy_mesh(active_mesh);
        gpu.destroy_texture(active_tex);
        active_has_tex = false;
    };

    auto decode_and_upload_matd = [&](const opents4::assets::DecodedMatd& md,
                                      opents4::render::GpuTexture& out_tex,
                                      bool& out_has_tex,
                                      opents4::core::Vec3& out_tint,
                                      std::string& out_label) {
        gpu.destroy_texture(out_tex);
        out_has_tex = false;
        out_tint = {0.72f, 0.82f, 0.92f};
        out_label = "default";

        if (md.has_diffuse_color &&
            (md.diffuse_color.x > 0.02f || md.diffuse_color.y > 0.02f || md.diffuse_color.z > 0.02f)) {
            out_tint = md.diffuse_color;
            out_label = "tint";
        }
        if (md.has_diffuse_map && has_client_resman) {
            std::vector<uint8_t> tex_raw;
            std::string te;
            if (resman.read(md.diffuse_key, tex_raw, te)) {
                opents4::assets::DdsHeader dh;
                std::vector<uint8_t> rgba;
                if (opents4::assets::decode_dds_rgba(tex_raw, dh, rgba, te)) {
                    bool has_alpha = false;
                    for (size_t p = 3; p < rgba.size(); p += 4) {
                        if (rgba[p] < 128) { has_alpha = true; break; }
                    }
                    if (gpu.upload_rgba_texture(dh.width, dh.height, rgba.data(), has_alpha, out_tex, te)) {
                        out_has_tex = true;
                        out_tint = {1.0f, 1.0f, 1.0f};
                        out_label = dh.fourcc + " " + std::to_string(dh.width) + "x" + std::to_string(dh.height)
                                  + (has_alpha ? " [cutout]" : "");
                    }
                }
            }
        }
    };

    auto update_title = [&]() {
        const auto& m = decoded[idx].second;
        std::string title = "OpenTS4 Metal [" + std::to_string(idx + 1) + "/" + std::to_string(decoded.size())
            + "] stride=" + std::to_string(m.stride)
            + " verts=" + std::to_string(m.positions.size())
            + " tris=" + std::to_string(m.indices.size() / 3)
            + " | " + active_mat_info
            + " | Arrows/M/G/B/A/T/W/S";
        SDL_SetWindowTitle(window, title.c_str());
    };

    auto load_current_matd = [&]() {
        gpu.destroy_texture(active_tex);
        active_has_tex = false;
        active_tint = {0.72f, 0.82f, 0.92f};
        active_mat_info = "default";
        if (current_matds.empty()) return;
        std::string lbl;
        decode_and_upload_matd(current_matds[mat_idx % current_matds.size()],
                               active_tex, active_has_tex, active_tint, lbl);
        active_mat_info = lbl + " (mat " + std::to_string(mat_idx + 1) + "/" + std::to_string(current_matds.size())
                        + ", groups=" + std::to_string(current_submeshes.size()) + ")";
        update_title();
    };

    auto frame_current = [&]() {
        release_current_gpu();
        const auto& m = decoded[idx].second;
        cam.target = m.center;
        cam.distance = m.radius * 3.2f;

        std::string ge;
        upload_decoded_mesh(gpu, m, active_mesh, ge);

        current_matds.clear();
        mat_idx = 0;
        std::vector<uint8_t> raw;
        std::string re;
        opents4::assets::RcolFile rcol;
        if (pkg.read_entry(*decoded[idx].first, raw, re) && rcol.parse(raw, re)) {
            for (const auto& ch : rcol.chunks()) {
                if (ch.tag_string() != "MATD" || ch.length < 44) continue;
                opents4::assets::DecodedMatd md;
                std::string me;
                if (opents4::assets::decode_matd_chunk(
                        std::span<const uint8_t>(raw).subspan(ch.position, ch.length),
                        rcol.external_refs(), md, me) &&
                    (md.has_diffuse_map || md.has_diffuse_color)) {
                    current_matds.push_back(std::move(md));
                }
            }
            std::vector<opents4::assets::DecodedMesh> subs;
            std::string se;
            if (opents4::assets::decode_rcol_submeshes(raw, subs, se)) {
                for (const auto& sm : subs) {
                    SubmeshGpu sg{};
                    if (!upload_decoded_mesh(gpu, sm, sg.mesh, se)) continue;
                    if (sm.matd_chunk_index >= 0 &&
                        static_cast<size_t>(sm.matd_chunk_index) < rcol.chunks().size()) {
                        const auto& mch = rcol.chunks()[static_cast<size_t>(sm.matd_chunk_index)];
                        opents4::assets::DecodedMatd md;
                        std::string me, lbl;
                        if (opents4::assets::decode_matd_chunk(
                                std::span<const uint8_t>(raw).subspan(mch.position, mch.length),
                                rcol.external_refs(), md, me)) {
                            decode_and_upload_matd(md, sg.tex, sg.has_tex, sg.tint, lbl);
                        }
                    }
                    current_submeshes.push_back(std::move(sg));
                }
            }
        }
        load_current_matd();

        std::cout << "[" << (idx + 1) << "/" << decoded.size() << "] inst=0x"
                  << std::hex << decoded[idx].first->key.instance << std::dec
                  << " stride=" << m.stride
                  << " verts=" << m.positions.size()
                  << " tris=" << (m.indices.size() / 3)
                  << " mat=" << active_mat_info << '\n';
    };
    frame_current();

    bool running = true;
    bool dragging = false;
    std::vector<opents4::render::GpuDrawCall> draws;
    const float clear_rgb[3] = {0.07f, 0.09f, 0.12f};
    const float light_dir[3] = {0.55f, 0.78f, 0.30f};

    while (running) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_EVENT_QUIT) {
                running = false;
            } else if (ev.type == SDL_EVENT_KEY_DOWN) {
                if (ev.key.key == SDLK_ESCAPE || ev.key.key == SDLK_Q) running = false;
                else if (ev.key.key == SDLK_RIGHT) { idx = (idx + 1) % decoded.size(); submesh_filter = -1; frame_current(); }
                else if (ev.key.key == SDLK_LEFT) { idx = (idx == 0) ? decoded.size() - 1 : idx - 1; submesh_filter = -1; frame_current(); }
                else if (ev.key.key == SDLK_G && !current_submeshes.empty()) {
                    submesh_filter = (submesh_filter + 1 >= static_cast<int>(current_submeshes.size())) ? -1 : (submesh_filter + 1);
                }
                else if (ev.key.key == SDLK_W) { show_wire = !show_wire; }
                else if (ev.key.key == SDLK_B) { cull_backfaces = !cull_backfaces; }
                else if (ev.key.key == SDLK_T) { use_textures = !use_textures; }
                else if (ev.key.key == SDLK_A) { alpha_cutout = !alpha_cutout; }
                else if (ev.key.key == SDLK_M && !current_matds.empty()) {
                    mat_idx = (mat_idx + 1) % current_matds.size();
                    load_current_matd();
                    std::cout << "  -> mat=" << active_mat_info << '\n';
                }
                else if (ev.key.key == SDLK_S) { auto_spin = !auto_spin; }
            } else if (ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN && ev.button.button == SDL_BUTTON_LEFT) {
                dragging = true;
            } else if (ev.type == SDL_EVENT_MOUSE_BUTTON_UP && ev.button.button == SDL_BUTTON_LEFT) {
                dragging = false;
            } else if (ev.type == SDL_EVENT_MOUSE_MOTION && dragging) {
                cam.orbit(-ev.motion.xrel * 0.008f, ev.motion.yrel * 0.008f);
            } else if (ev.type == SDL_EVENT_MOUSE_WHEEL) {
                cam.zoom(-ev.wheel.y * (decoded[idx].second.radius * 0.25f));
            }
        }

        if (auto_spin && !dragging) {
            cam.orbit(0.008f, 0.0f);
        }

        draws.clear();
        if (current_submeshes.size() > 1 && mat_idx == 0) {
            for (size_t si = 0; si < current_submeshes.size(); ++si) {
                if (submesh_filter >= 0 && static_cast<int>(si) != submesh_filter) continue;
                const auto& sg = current_submeshes[si];
                opents4::render::GpuDrawCall dc{};
                dc.mesh = &sg.mesh;
                dc.texture = (use_textures && sg.has_tex) ? &sg.tex : nullptr;
                dc.tint[0] = sg.tint.x; dc.tint[1] = sg.tint.y; dc.tint[2] = sg.tint.z; dc.tint[3] = 1.0f;
                dc.alpha_cutout = alpha_cutout && sg.has_tex && sg.tex.has_alpha_cutout;
                dc.double_sided = !cull_backfaces;
                draws.push_back(dc);

                if (show_wire) {
                    opents4::render::GpuDrawCall wd = dc;
                    wd.wireframe = true;
                    wd.tint[0] = 0.40f; wd.tint[1] = 0.86f; wd.tint[2] = 1.0f; wd.tint[3] = 1.0f;
                    draws.push_back(wd);
                }
            }
        } else {
            opents4::render::GpuDrawCall dc{};
            dc.mesh = &active_mesh;
            dc.texture = (use_textures && active_has_tex) ? &active_tex : nullptr;
            dc.tint[0] = active_tint.x; dc.tint[1] = active_tint.y; dc.tint[2] = active_tint.z; dc.tint[3] = 1.0f;
            dc.alpha_cutout = alpha_cutout && active_has_tex && active_tex.has_alpha_cutout;
            dc.double_sided = !cull_backfaces;
            draws.push_back(dc);

            if (show_wire) {
                opents4::render::GpuDrawCall wd = dc;
                wd.wireframe = true;
                wd.tint[0] = 0.40f; wd.tint[1] = 0.86f; wd.tint[2] = 1.0f; wd.tint[3] = 1.0f;
                draws.push_back(wd);
            }
        }

        gpu.render_frame(cam, draws, clear_rgb, light_dir);
    }

    release_current_gpu();
    gpu.shutdown();
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
