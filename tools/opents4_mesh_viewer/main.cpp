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
//   S            : toggle auto-orbit spin
//   --summary    : headless verify decoding sample real MODLs and exit
//   Esc / Q      : quit

#include "assets/dbpf.hpp"
#include "assets/mesh_rcol.hpp"
#include "assets/rcol.hpp"
#include "render/camera.hpp"
#include "render/shaded_mesh.hpp"

#include <SDL3/SDL.h>

#include <cstdint>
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
    bool summary_only = false;
    int dump_count = 0;

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--pkg" && i + 1 < argc) {
            pkg_path = argv[++i];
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

    SDL_Window* window = SDL_CreateWindow("OpenTS4 Real Maxis 3D Mesh Viewer (SDL3)", 1024, 768, SDL_WINDOW_RESIZABLE);
    SDL_Renderer* renderer = window ? SDL_CreateRenderer(window, nullptr) : nullptr;
    if (!window || !renderer) {
        std::cerr << "SDL window/renderer failed: " << SDL_GetError() << '\n';
        if (window) SDL_DestroyWindow(window);
        SDL_Quit();
        return 4;
    }

    size_t idx = 0;
    opents4::render::OrbitCamera cam;
    auto frame_current = [&]() {
        const auto& m = decoded[idx].second;
        cam.target = m.center;
        cam.distance = m.radius * 3.2f;
        std::cout << "[" << (idx + 1) << "/" << decoded.size() << "] inst=0x"
                  << std::hex << decoded[idx].first->key.instance << std::dec
                  << " stride=" << m.stride
                  << " verts=" << m.positions.size()
                  << " tris=" << (m.indices.size() / 3) << '\n';
    };
    frame_current();

    bool running = true;
    bool dragging = false;
    bool show_wire = false;
    bool auto_spin = true;
    std::vector<opents4::render::ShadedTriangle> tris;
    std::vector<SDL_Vertex> verts;
    opents4::render::ShadeOptions shade_opts;

    while (running) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_EVENT_QUIT) {
                running = false;
            } else if (ev.type == SDL_EVENT_KEY_DOWN) {
                if (ev.key.key == SDLK_ESCAPE || ev.key.key == SDLK_Q) running = false;
                else if (ev.key.key == SDLK_RIGHT) { idx = (idx + 1) % decoded.size(); frame_current(); }
                else if (ev.key.key == SDLK_LEFT) { idx = (idx == 0) ? decoded.size() - 1 : idx - 1; frame_current(); }
                else if (ev.key.key == SDLK_W) { show_wire = !show_wire; }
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

        // Draw depth-sorted flat-shaded 3D triangles via SDL_RenderGeometry.
        const auto& mesh = decoded[idx].second;
        opents4::render::build_shaded_triangles(mesh.positions, mesh.indices, cam, fw, fh, shade_opts, tris);
        verts.clear();
        verts.reserve(tris.size() * 3);
        for (const auto& t : tris) {
            const SDL_FColor col{
                static_cast<float>(t.r) / 255.0f,
                static_cast<float>(t.g) / 255.0f,
                static_cast<float>(t.b) / 255.0f,
                1.0f,
            };
            verts.push_back(SDL_Vertex{{t.x0, t.y0}, col, {0.0f, 0.0f}});
            verts.push_back(SDL_Vertex{{t.x1, t.y1}, col, {0.0f, 0.0f}});
            verts.push_back(SDL_Vertex{{t.x2, t.y2}, col, {0.0f, 0.0f}});
        }
        if (!verts.empty()) {
            SDL_RenderGeometry(renderer, nullptr, verts.data(), static_cast<int>(verts.size()), nullptr, 0);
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

        SDL_RenderPresent(renderer);
        SDL_Delay(16);
    }

    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
