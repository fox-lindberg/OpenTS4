// tools/opents4_mesh_viewer/main.cpp
//
// Native SDL3 3D wireframe viewer for REAL Maxis MODL/VBUF/IBUF objects read
// straight from the user's own ClientFullBuild0.package (--pkg <path>).
// Zero Maxis assets are hardcoded into OpenTS4.
// Controls:
//   Left-drag    : orbit camera
//   Scroll       : zoom in/out
//   Left / Right : previous / next real Maxis 3D object
//   W            : toggle wireframe overlay
//   T            : toggle MATD/DST diffuse texture
//   A            : toggle alpha blending (for foliage/plants)
//   M            : cycle MATD material swatches on current object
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
#include "render/shaded_mesh.hpp"
#include "render/software_zbuf.hpp"

#include <SDL3/SDL.h>

#include <cstdint>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

namespace {

void draw_edge(
    SDL_Renderer* renderer,
    const opents4::render::OrbitCamera& cam,
    float w,
    float h,
    const opents4::core::Vec3& a,
    const opents4::core::Vec3& b
) {
    const auto pa = cam.project(a, w, h);
    const auto pb = cam.project(b, w, h);
    if (pa.visible && pb.visible) {
        SDL_RenderLine(renderer, pa.x, pa.y, pb.x, pb.y);
    }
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
        std::cerr << "Usage: " << argv[0] << " --pkg <.../ClientFullBuild0.package> [--summary]\n";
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
                          << " v=" << ch.version << " len=" << ch.length;
                if (ch.tag_string() == "VRTF" && ch.length >= 20) {
                    const uint32_t stride = raw[ch.position + 8] | (raw[ch.position + 9] << 8)
                                          | (raw[ch.position + 10] << 16) | (raw[ch.position + 11] << 24);
                    const uint32_t ecount = raw[ch.position + 12] | (raw[ch.position + 13] << 8)
                                          | (raw[ch.position + 14] << 16) | (raw[ch.position + 15] << 24);
                    std::cout << " stride=" << stride << " elems=" << ecount;
                    for (uint32_t ei = 0; ei < ecount && ch.position + 16 + (ei + 1) * 4 <= raw.size(); ++ei) {
                        const uint8_t* ep = raw.data() + ch.position + 16 + ei * 4;
                        std::cout << " [u=" << int(ep[0]) << ",f=" << int(ep[1]) << ",i=" << int(ep[2]) << ",o=" << int(ep[3]) << "]";
                    }
                }
                std::cout << '\n';
            }
            for (const auto& er : rcol.external_refs()) {
                std::cout << "  ext T=0x" << std::hex << er.type << " I=0x" << er.instance
                          << " G=0x" << er.group << std::dec << '\n';
            }
            // Dump MLOD chunk hex (mesh group table) + first MATD chunk with length >= 200.
            for (const auto& ch : rcol.chunks()) {
                if (ch.tag_string() == "MLOD" && ch.length >= 32) {
                    const size_t n = std::min<size_t>(ch.length, 256);
                    std::cout << "  MLOD hex (" << n << "/" << ch.length << "): ";
                    for (size_t b = 0; b < n; ++b) {
                        const uint8_t v = raw[ch.position + b];
                        constexpr char hx[] = "0123456789abcdef";
                        std::cout << hx[v >> 4] << hx[v & 15];
                        if ((b + 1) % 4 == 0) std::cout << ' ';
                    }
                    std::cout << '\n';
                    break;
                }
            }
            for (const auto& ch : rcol.chunks()) {
                if (ch.tag_string() == "MATD" && ch.length >= 200) {
                    const size_t n = std::min<size_t>(ch.length, 160);
                    std::cout << "  MATD hex (" << n << "/" << ch.length << "): ";
                    for (size_t b = 0; b < n; ++b) {
                        const uint8_t v = raw[ch.position + b];
                        constexpr char hx[] = "0123456789abcdef";
                        std::cout << hx[v >> 4] << hx[v & 15];
                        if ((b + 1) % 4 == 0) std::cout << ' ';
                    }
                    std::cout << '\n';
                    break;
                }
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
        // Also report MATD/DiffuseMap stats across the sampled MODLs.
        size_t matd_ok = 0, diffuse_inline = 0, diffuse_color = 0;
        for (const auto& [e, _] : decoded) {
            std::vector<uint8_t> raw;
            std::string re;
            opents4::assets::RcolFile rcol;
            if (!pkg.read_entry(*e, raw, re) || !rcol.parse(raw, re)) continue;
            for (const auto& ch : rcol.chunks()) {
                if (ch.tag_string() != "MATD" || ch.length < 44) continue;
                opents4::assets::DecodedMatd md;
                std::string me;
                if (opents4::assets::decode_matd_chunk(
                        std::span<const uint8_t>(raw).subspan(ch.position, ch.length),
                        rcol.external_refs(), md, me)) {
                    ++matd_ok;
                    if (md.has_diffuse_map) ++diffuse_inline;
                    if (md.has_diffuse_color) ++diffuse_color;
                    break;
                }
            }
        }
        std::cout << "  MATD parsed: " << matd_ok << "/" << decoded.size()
                  << " | with DiffuseMap: " << diffuse_inline
                  << " | with DiffuseColor: " << diffuse_color << '\n';
        return decoded.empty() ? 3 : 0;
    }

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::cerr << "SDL_Init failed: " << SDL_GetError() << '\n';
        return 4;
    }

    SDL_Window* window = SDL_CreateWindow("OpenTS4 Real Maxis 3D Mesh Viewer (SDL3)", 1024, 768, SDL_WINDOW_RESIZABLE);
    SDL_Renderer* renderer = window ? SDL_CreateRenderer(window, nullptr) : nullptr;
    if (!window || !renderer) {
        std::cerr << "SDL window/renderer failed: " << SDL_GetError() << '\n';
        if (window) SDL_DestroyWindow(window);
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
                if (resman.mount_package(entry.path(), 0, me)) {
                    ++mounted;
                }
            }
        }
        has_client_resman = (mounted > 0);
        std::cout << "Mounted " << mounted << " ClientFullBuild packages ("
                  << resman.unique_resource_count() << " unique resources)\n";
        // When browsing with real client textures, filter out untextured stride=8 proxy MODLs.
        std::erase_if(decoded, [](const auto& item) {
            return item.second.stride <= 8 || item.second.uvs.empty();
        });
        std::cout << "Filtered to " << decoded.size() << " textured VRTF meshes (stride > 8)\n";
        if (decoded.empty()) {
            std::cerr << "No textured VRTF meshes found in package.\n";
            SDL_DestroyRenderer(renderer);
            SDL_DestroyWindow(window);
            SDL_Quit();
            return 3;
        }
    }

    struct SubmeshRender {
        opents4::assets::DecodedMesh mesh;
        std::vector<uint8_t> rgba;
        int tex_w = 0;
        int tex_h = 0;
        bool has_alpha = false;
        opents4::render::ShadeOptions shade{};
    };

    size_t idx = 0;
    size_t mat_idx = 0;
    std::vector<opents4::assets::DecodedMatd> current_matds;
    std::vector<SubmeshRender> current_submeshes;
    opents4::render::OrbitCamera cam;
    std::vector<uint8_t> active_rgba;
    int active_tex_w = 0;
    int active_tex_h = 0;
    bool active_tex_has_alpha = false;
    SDL_Texture* fb_tex = nullptr;
    int fb_w = 0;
    int fb_h = 0;
    opents4::render::SoftwareZBuffer zbuf;
    opents4::render::ShadeOptions shade_opts;
    std::string active_mat_info = "untextured";
    bool alpha_blend = true;

    auto decode_matd_into = [&](const opents4::assets::DecodedMatd& md,
                                std::vector<uint8_t>& out_rgba, int& out_w, int& out_h,
                                bool& out_alpha, opents4::render::ShadeOptions& out_shade,
                                std::string& out_label) {
        out_rgba.clear();
        out_w = 0;
        out_h = 0;
        out_alpha = false;
        out_shade.base_color = {0.72f, 0.82f, 0.92f};
        out_label = "default";

        if (md.has_diffuse_color &&
            (md.diffuse_color.x > 0.02f || md.diffuse_color.y > 0.02f || md.diffuse_color.z > 0.02f)) {
            out_shade.base_color = md.diffuse_color;
            out_label = "tint";
        }
        if (md.has_diffuse_map && has_client_resman) {
            std::vector<uint8_t> tex_raw;
            std::string te;
            if (resman.read(md.diffuse_key, tex_raw, te)) {
                opents4::assets::DdsHeader dh;
                std::vector<uint8_t> rgba;
                if (opents4::assets::decode_dds_rgba(tex_raw, dh, rgba, te)) {
                    out_rgba = std::move(rgba);
                    out_w = static_cast<int>(dh.width);
                    out_h = static_cast<int>(dh.height);
                    for (size_t p = 3; p < out_rgba.size(); p += 4) {
                        if (out_rgba[p] < 128) { out_alpha = true; break; }
                    }
                    out_shade.base_color = {1.0f, 1.0f, 1.0f};
                    out_label = dh.fourcc + " " + std::to_string(dh.width) + "x" + std::to_string(dh.height)
                              + (out_alpha ? " [cutout]" : "");
                }
            }
        }
    };

    auto load_current_matd = [&]() {
        active_rgba.clear();
        active_tex_w = 0;
        active_tex_h = 0;
        active_tex_has_alpha = false;
        shade_opts.base_color = {0.72f, 0.82f, 0.92f};
        active_mat_info = "default";
        if (current_matds.empty()) return;
        std::string lbl;
        decode_matd_into(current_matds[mat_idx % current_matds.size()],
                         active_rgba, active_tex_w, active_tex_h, active_tex_has_alpha, shade_opts, lbl);
        active_mat_info = lbl + " (mat " + std::to_string(mat_idx + 1) + "/" + std::to_string(current_matds.size())
                        + ", submeshes=" + std::to_string(current_submeshes.size()) + ")";
    };

    auto frame_current = [&]() {
        const auto& m = decoded[idx].second;
        cam.target = m.center;
        cam.distance = m.radius * 3.2f;

        current_matds.clear();
        current_submeshes.clear();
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
            // Decode ALL submeshes in this MODL, each paired with its own nearest MATD.
            std::vector<opents4::assets::DecodedMesh> subs;
            std::string se;
            if (opents4::assets::decode_rcol_submeshes(raw, subs, se)) {
                for (auto& sm : subs) {
                    SubmeshRender sr{};
                    if (sm.matd_chunk_index >= 0 &&
                        static_cast<size_t>(sm.matd_chunk_index) < rcol.chunks().size()) {
                        const auto& mch = rcol.chunks()[static_cast<size_t>(sm.matd_chunk_index)];
                        opents4::assets::DecodedMatd md;
                        std::string me, lbl;
                        if (opents4::assets::decode_matd_chunk(
                                std::span<const uint8_t>(raw).subspan(mch.position, mch.length),
                                rcol.external_refs(), md, me)) {
                            decode_matd_into(md, sr.rgba, sr.tex_w, sr.tex_h, sr.has_alpha, sr.shade, lbl);
                        }
                    }
                    sr.mesh = std::move(sm);
                    current_submeshes.push_back(std::move(sr));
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
    bool show_wire = false;
    bool use_textures = true;
    bool auto_spin = true;
    bool cull_backfaces = false;
    int submesh_filter = -1; // -1 = all submeshes, 0..N-1 = isolate one group/geo_state
    std::vector<opents4::render::ShadedTriangle> tris;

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
                else if (ev.key.key == SDLK_A) {
                    alpha_blend = !alpha_blend;
                }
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

        int rw = 1024, rh = 768;
        SDL_GetRenderOutputSize(renderer, &rw, &rh);
        const float fw = static_cast<float>(rw);
        const float fh = static_cast<float>(rh);

        SDL_SetRenderDrawColor(renderer, 18, 22, 30, 255);
        SDL_RenderClear(renderer);

        // Cap internal CPU Z-buffer to 960x720 (Metal upscales cleanly to Retina) for smooth 60fps.
        const int target_w = std::min(rw, 960);
        const int target_h = std::min(rh, 720);
        const float zfw = static_cast<float>(target_w);
        const float zfh = static_cast<float>(target_h);
        if (target_w != fb_w || target_h != fb_h || !fb_tex) {
            if (fb_tex) SDL_DestroyTexture(fb_tex);
            fb_w = target_w;
            fb_h = target_h;
            fb_tex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STREAMING, fb_w, fb_h);
            zbuf.resize(fb_w, fb_h);
        }
        zbuf.clear(18, 22, 30, 255);

        const auto& mesh = decoded[idx].second;
        if (current_submeshes.size() > 1 && mat_idx == 0) {
            // Render all submeshes (or the isolated group when G is pressed).
            for (size_t si = 0; si < current_submeshes.size(); ++si) {
                if (submesh_filter >= 0 && static_cast<int>(si) != submesh_filter) continue;
                const auto& sr = current_submeshes[si];
                opents4::render::RgbaTextureView tv{};
                const opents4::render::RgbaTextureView* tp = nullptr;
                if (use_textures && !sr.rgba.empty()) {
                    tv.pixels = sr.rgba.data();
                    tv.width = sr.tex_w;
                    tv.height = sr.tex_h;
                    tv.alpha_cutout = alpha_blend && sr.has_alpha;
                    tp = &tv;
                }
                opents4::render::build_shaded_triangles(
                    sr.mesh.positions, sr.mesh.indices, cam, zfw, zfh, sr.shade, tris, &sr.mesh.uvs);
                for (const auto& t : tris) {
                    zbuf.rasterize_triangle(t, t.z0, t.z1, t.z2, tp, sr.shade.base_color, cull_backfaces);
                }
            }
        } else {
            opents4::render::RgbaTextureView tex_view{};
            const opents4::render::RgbaTextureView* tex_ptr = nullptr;
            if (use_textures && !active_rgba.empty()) {
                tex_view.pixels = active_rgba.data();
                tex_view.width = active_tex_w;
                tex_view.height = active_tex_h;
                tex_view.alpha_cutout = alpha_blend && active_tex_has_alpha;
                tex_ptr = &tex_view;
            }
            opents4::render::build_shaded_triangles(
                mesh.positions, mesh.indices, cam, zfw, zfh, shade_opts, tris, &mesh.uvs);
            for (const auto& t : tris) {
                zbuf.rasterize_triangle(t, t.z0, t.z1, t.z2, tex_ptr, shade_opts.base_color, cull_backfaces);
            }
        }
        if (fb_tex) {
            SDL_UpdateTexture(fb_tex, nullptr, zbuf.pixels(), zbuf.pitch_bytes());
            SDL_RenderTexture(renderer, fb_tex, nullptr, nullptr);
        }

        if (show_wire) {
            SDL_SetRenderDrawColor(renderer, 100, 220, 255, 180);
            for (size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
                const auto& v0 = mesh.positions[mesh.indices[i + 0]];
                const auto& v1 = mesh.positions[mesh.indices[i + 1]];
                const auto& v2 = mesh.positions[mesh.indices[i + 2]];
                draw_edge(renderer, cam, fw, fh, v0, v1);
                draw_edge(renderer, cam, fw, fh, v1, v2);
                draw_edge(renderer, cam, fw, fh, v2, v0);
            }
        }

        // Crisp on-screen HUD overlay.
        SDL_SetRenderDrawColor(renderer, 12, 16, 24, 210);
        const SDL_FRect hud_bar{0.0f, 0.0f, fw, 46.0f};
        SDL_RenderFillRect(renderer, &hud_bar);
        SDL_SetRenderDrawColor(renderer, 225, 240, 255, 255);
        const std::string line1 =
            "[" + std::to_string(idx + 1) + "/" + std::to_string(decoded.size()) + "]"
            + " stride=" + std::to_string(mesh.stride)
            + " verts=" + std::to_string(mesh.positions.size())
            + " tris=" + std::to_string(mesh.indices.size() / 3)
            + " mat=" + active_mat_info;
        SDL_RenderDebugText(renderer, 12.0f, 10.0f, line1.c_str());
        SDL_SetRenderDrawColor(renderer, 150, 180, 210, 255);
        SDL_RenderDebugText(
            renderer, 12.0f, 26.0f,
            "Left/Right: model | M: swatch | G: group | B: cull | A: alpha | T: tex | W: wire | S: spin");

        SDL_RenderPresent(renderer);
        SDL_Delay(16);
    }

    if (fb_tex) {
        SDL_DestroyTexture(fb_tex);
    }
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
