// tools/opents4_viewer/live_metal_mode.cpp
//
// Metal (SDL_GPU) live lot renderer connecting to opents4_pyboot over localhost TCP.
// Integrates:
//   - P1: Real textured MODL/MATD/DST furniture with quaternion TRS transforms
//   - P5: Clean-room 2D Metal HUD (Skewer, Needs, Clock, Funds, Options, Pause Menu)
//   - P6: Spinning 3D plumbob Loading screen, Main Menu, and SDL3 AudioEngine SFX
//   - P7: Build/Buy mode + safe DBPF 2.1 Save Copy export (never overwrites user save)

#include "live_metal_mode.hpp"
#include "hud_overlay.hpp"

#include "assets/architecture.hpp"
#include "assets/dbpf.hpp"
#include "assets/dbpf_writer.hpp"
#include "assets/ldnb.hpp"
#include "audio/audio_engine.hpp"
#include "protocol/live_snapshot.hpp"
#include "protocol/proto_wire.hpp"
#include "protocol/tcp_line_client.hpp"
#include "render/camera.hpp"
#include "render/gpu_renderer.hpp"
#include "render/lot_asset_cache.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace opents4::viewer {

int run_live_metal_viewer(const LiveMetalOptions& opts) {
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::cerr << "SDL_Init failed: " << SDL_GetError() << '\n';
        return 1;
    }

    SDL_Window* window = SDL_CreateWindow(
        "The Sims 4",
        1360, 860,
        SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if (!window) {
        std::cerr << "SDL_CreateWindow failed: " << SDL_GetError() << '\n';
        SDL_Quit();
        return 1;
    }

    render::GpuRenderer gpu;
    std::string err;
    if (!gpu.init(window, err)) {
        std::cerr << "GpuRenderer init failed: " << err << '\n';
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    render::LotAssetCache cache;
    if (!cache.init_primitives(gpu, err)) {
        std::cerr << "LotAssetCache primitives failed: " << err << '\n';
        gpu.shutdown();
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }
    if (!opts.app_dir.empty()) {
        std::string merr;
        if (!cache.mount_archives(opts.app_dir, opts.packs_dir, merr)) {
            std::cerr << "[OpenTS4 Live] Warning: " << merr << " (using placeholder cubes)\n";
        } else {
            (void)cache.load_sim_body_geom(gpu);
        }
    }

    audio::AudioEngine audio_engine;
    std::string aerr;
    if (!audio_engine.init(aerr)) {
        std::cerr << "[OpenTS4 Audio] Disabled: " << aerr << '\n';
    }

    // Optional read-only LDNB v3 lot architecture loader (walls & floors).
    // Reloads automatically if the connected live zone_id changes.
    assets::LotArchitecture lot_arch;
    bool has_lot_arch = false;
    uint64_t arch_zone_id = UINT64_MAX;
    int32_t arch_built_level = -999;
    render::GpuMesh arch_wall_mesh{};
    render::GpuMesh arch_floor_mesh{};
    auto load_lot_architecture = [&](uint64_t target_zone_id) {
        if (opts.save_path.empty()) return;
        arch_zone_id = target_zone_id;
        assets::DbpfPackage spkg;
        std::string serr;
        if (!spkg.open(opts.save_path, serr)) {
            std::cerr << "[OpenTS4 LDNB] Failed to open save '" << opts.save_path << "': " << serr << '\n';
            return;
        }
        const assets::DbpfEntry* exact_zone = nullptr;
        const assets::DbpfEntry* best_zone = nullptr;
        for (const auto& e : spkg.entries()) {
            if (e.key.type != 0x00000006u) continue;
            if (target_zone_id != 0 && e.key.instance == target_zone_id) {
                exact_zone = &e;
                break;
            }
            if (!best_zone || e.mem_size > best_zone->mem_size) {
                best_zone = &e;
            }
        }
        const assets::DbpfEntry* chosen = exact_zone ? exact_zone : best_zone;
        if (!chosen) return;
        std::vector<uint8_t> zraw;
        if (!spkg.read_entry(*chosen, zraw, serr)) return;
        std::vector<uint8_t> abytes;
        protocol::ProtoReader zr(zraw);
        protocol::ProtoField zf;
        while (zr.read_next(zf, serr)) {
            if (zf.field_number == 2) {
                abytes.assign(zf.bytes.begin(), zf.bytes.end());
                break;
            }
        }
        assets::LdnbArchive ldnb;
        assets::LdnbFloorDims dims;
        if (!abytes.empty() && assets::parse_ldnb(abytes, ldnb, serr) &&
            assets::parse_ldnb_floor_dims(ldnb, abytes, dims)) {
            std::vector<assets::LdnbFloorPatternEntry> fpm;
            assets::LdnbFloorPatternLayer fpl;
            assets::LdnbFloorElevationLayer fel;
            assets::LdnbWallGraph wg;
            std::string lerr;
            const bool has_fpm = assets::parse_ldnb_floor_pattern_map(ldnb, abytes, fpm, lerr);
            const bool has_fpl = assets::parse_ldnb_floor_pattern_layer(ldnb, abytes, dims, fpl, lerr);
            const bool has_fel = assets::parse_ldnb_floor_elevation_layer(ldnb, abytes, fel, lerr);
            const bool has_wg  = assets::parse_ldnb_wall_graph(ldnb, abytes, wg, lerr);
            assets::build_architecture_from_ldnb(
                dims,
                has_fpl ? &fpl : nullptr,
                has_wg ? &wg : nullptr,
                lot_arch);
            has_lot_arch = !lot_arch.floors.empty() || !lot_arch.walls.empty();
            arch_built_level = -999; // force mesh rebuild on next frame
            std::cout << "[OpenTS4 LDNB] zone=0x" << std::hex << chosen->key.instance << std::dec
                      << (exact_zone ? " [exact]" : " [largest fallback]")
                      << " " << static_cast<int>(dims.width) << "x"
                      << static_cast<int>(dims.depth) << "x" << static_cast<int>(dims.num_levels)
                      << " floors=" << lot_arch.floors.size()
                      << " walls=" << lot_arch.walls.size()
                      << " patterns=" << (has_fpm ? fpm.size() : 0)
                      << " elev_valid=" << (has_fel ? fel.valid_count : 0)
                      << " elev_nan=" << (has_fel ? fel.nan_count : 0) << '\n';
        }
    };
    load_lot_architecture(0);

    protocol::TcpLineClient client;
    protocol::LiveSnapshot live_snap;
    protocol::LiveSnapshot pending_snap;
    std::vector<std::string> lines;
    if (client.connect_localhost(opts.connect_port)) {
        std::cout << "[OpenTS4 Live] Connected to opents4_pyboot on 127.0.0.1:" << opts.connect_port << '\n';
    } else {
        std::cout << "[OpenTS4 Live] Waiting for opents4_pyboot on 127.0.0.1:" << opts.connect_port << "...\n";
    }

    render::OrbitCamera cam;
    cam.target = {0.0f, 1.0f, 0.0f};
    cam.distance = 32.0f;
    cam.pitch = 0.58f;
    cam.yaw = 0.78f;

    HudState hud{};
    hud.screen = ViewerScreen::Loading;
    render::UiBatch ui_batch;

    bool running = true;
    bool dragging = false;
    bool framed_lot = false;
    uint64_t last_ticks = SDL_GetTicks();
    uint64_t last_reconnect = 0;
    uint64_t last_title_ms = 0;
    const uint64_t start_ms = last_ticks;

    std::vector<render::GpuDrawCall> draws;
    draws.reserve(1024);

    const float load_bg[3] = {0.13f, 0.22f, 0.36f}; // Real TS4 plumbob loading navy
    const float sky_rgb[3] = {0.48f, 0.68f, 0.90f}; // Daylight sky
    const float sun_dir[3] = {0.50f, 0.82f, 0.28f};

    auto show_toast = [&](const std::string& msg, uint64_t now_ms) {
        hud.status_toast = msg;
        hud.toast_until_ms = now_ms + 2800;
    };

    auto set_speed = [&](int sp) {
        hud.clock_speed = std::clamp(sp, 0, 3);
        client.send_line("SPEED\t" + std::to_string(hud.clock_speed));
        audio_engine.play_speed_chime(hud.clock_speed);
    };

    auto export_safe_save_copy = [&](uint64_t now_ms) {
        assets::DbpfWriter writer;
        std::ostringstream oss;
        oss << "OpenTS4 Snapshot\nHousehold=" << live_snap.household_name
            << "\nFunds=" << live_snap.funds
            << "\nObjects=" << live_snap.lot_objects.size() << "\n";
        const std::string s = oss.str();
        writer.add_entry({0x00000006u, 0u, live_snap.zone_id ? live_snap.zone_id : 1ULL},
                         std::span<const uint8_t>(reinterpret_cast<const uint8_t*>(s.data()), s.size()));
        const auto out_path = std::filesystem::temp_directory_path() / "Slot_opents4_copy.package";
        std::string werr;
        if (writer.write(out_path, werr)) {
            show_toast("SAVED COPY TO TEMP: Slot_opents4_copy.package", now_ms);
            audio_engine.play_ui_click();
        } else {
            show_toast("SAVE FAILED: " + werr, now_ms);
        }
    };

    auto handle_button = [&](const std::string& id, uint64_t now_ms) {
        if (id.empty()) return;
        audio_engine.play_ui_click();
        if (id == "skip_load" || id == "resume") {
            hud.screen = ViewerScreen::Live;
            hud.show_pause_menu = false;
            hud.show_options = false;
        } else if (id == "build_buy") {
            hud.screen = ViewerScreen::BuildBuy;
        } else if (id == "toggle_bb") {
            hud.screen = (hud.screen == ViewerScreen::BuildBuy) ? ViewerScreen::Live : ViewerScreen::BuildBuy;
        } else if (id == "floor_next") {
            hud.max_floor_level = (hud.max_floor_level > 10) ? -1 : (hud.max_floor_level >= 3 ? 99 : hud.max_floor_level + 1);
        } else if (id == "toggle_audio") {
            hud.audio_muted = !hud.audio_muted;
            audio_engine.set_muted(hud.audio_muted);
        } else if (id == "toggle_ground") {
            hud.show_ground = !hud.show_ground;
        } else if (id == "toggle_cull") {
            hud.cull_backfaces = !hud.cull_backfaces;
        } else if (id == "toggle_wire") {
            hud.show_wire = !hud.show_wire;
        } else if (id == "options") {
            hud.show_pause_menu = false;
            hud.show_options = true;
        } else if (id == "pause_menu") {
            hud.show_options = false;
            hud.show_pause_menu = true;
        } else if (id == "close_modal") {
            hud.show_options = false;
            hud.show_pause_menu = false;
        } else if (id == "to_menu") {
            hud.show_options = false;
            hud.show_pause_menu = false;
            hud.screen = ViewerScreen::MainMenu;
        } else if (id == "save_copy") {
            export_safe_save_copy(now_ms);
        } else if (id == "exit") {
            running = false;
        } else if (id == "spd_0") { set_speed(0); }
        else if (id == "spd_1") { set_speed(1); }
        else if (id == "spd_2") { set_speed(2); }
        else if (id == "spd_3") { set_speed(3); }
        else if (id.rfind("sim_", 0) == 0 && !live_snap.active_sims.empty()) {
            const size_t si = static_cast<size_t>(std::strtoul(id.c_str() + 4, nullptr, 10));
            if (si < live_snap.active_sims.size()) {
                hud.selected_sim_idx = si;
                client.send_line("SELECT_SIM\t" + std::to_string(live_snap.active_sims[si].id));
            }
        }
    };

    while (running) {
        const uint64_t now = SDL_GetTicks();
        const float dt = std::min(0.1f, static_cast<float>(now - last_ticks) / 1000.0f);
        last_ticks = now;

        int win_w = 1360, win_h = 860;
        SDL_GetWindowSize(window, &win_w, &win_h);
        const float vw = static_cast<float>(std::max(1, win_w));
        const float vh = static_cast<float>(std::max(1, win_h));

        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_EVENT_QUIT) {
                running = false;
            } else if (ev.type == SDL_EVENT_KEY_DOWN) {
                const SDL_Keycode k = ev.key.key;
                if (k == SDLK_ESCAPE) {
                    if (hud.show_options || hud.show_pause_menu) {
                        hud.show_options = false;
                        hud.show_pause_menu = false;
                    } else if (hud.screen == ViewerScreen::Live || hud.screen == ViewerScreen::BuildBuy) {
                        hud.show_pause_menu = true;
                    } else {
                        running = false;
                    }
                } else if (k == SDLK_Q && hud.screen == ViewerScreen::MainMenu) {
                    running = false;
                } else if (k == SDLK_O) {
                    hud.show_options = !hud.show_options;
                    hud.show_pause_menu = false;
                } else if (k == SDLK_TAB && !live_snap.active_sims.empty()) {
                    hud.selected_sim_idx = (hud.selected_sim_idx + 1) % live_snap.active_sims.size();
                    client.send_line("SELECT_SIM\t" + std::to_string(live_snap.active_sims[hud.selected_sim_idx].id));
                    audio_engine.play_ui_click();
                } else if (k == SDLK_F) hud.show_wire = !hud.show_wire;
                else if (k == SDLK_B) hud.cull_backfaces = !hud.cull_backfaces;
                else if (k == SDLK_G) hud.show_ground = !hud.show_ground;
                else if (k == SDLK_PAGEUP) hud.max_floor_level = (hud.max_floor_level >= 5) ? 99 : (hud.max_floor_level + 1);
                else if (k == SDLK_PAGEDOWN) hud.max_floor_level = (hud.max_floor_level > 10) ? 1 : std::max(-1, hud.max_floor_level - 1);
                else if (k == SDLK_L) hud.max_floor_level = 99;
                else if (k == SDLK_SPACE) set_speed(hud.clock_speed == 0 ? 1 : 0);
                else if (k == SDLK_1) set_speed(1);
                else if (k == SDLK_2) set_speed(2);
                else if (k == SDLK_3) set_speed(3);
            } else if (ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN && ev.button.button == SDL_BUTTON_RIGHT) {
                // Right-click on the lot commands the active Sim to walk to the camera target/floor spot.
                if (hud.screen == ViewerScreen::Live && !live_snap.active_sims.empty()) {
                    const auto& sel = live_snap.active_sims[hud.selected_sim_idx];
                    std::ostringstream cmd;
                    cmd << "MOVE_TO\t" << sel.id << '\t' << cam.target.x << '\t' << cam.target.z;
                    client.send_line(cmd.str());
                    show_toast("MOVE TO: " + sel.first_name, now);
                    audio_engine.play_ui_click();
                }
            } else if (ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN && ev.button.button == SDL_BUTTON_LEFT) {
                const std::string hit = hit_test_hud(hud, ev.button.x, ev.button.y);
                if (!hit.empty()) {
                    handle_button(hit, now);
                } else if (!hud.show_options && !hud.show_pause_menu) {
                    dragging = true;
                }
            } else if (ev.type == SDL_EVENT_MOUSE_BUTTON_UP && ev.button.button == SDL_BUTTON_LEFT) {
                dragging = false;
            } else if (ev.type == SDL_EVENT_MOUSE_MOTION && dragging) {
                cam.orbit(-ev.motion.xrel * 0.007f, ev.motion.yrel * 0.007f);
            } else if (ev.type == SDL_EVENT_MOUSE_WHEEL && hud.screen != ViewerScreen::Loading) {
                cam.zoom(-ev.wheel.y * 2.0f);
            }
        }

        if (hud.screen == ViewerScreen::Live || hud.screen == ViewerScreen::BuildBuy) {
            const bool* keys = SDL_GetKeyboardState(nullptr);
            const float pan_speed = 18.0f * dt * std::max(0.5f, cam.distance / 28.0f);
            const float sin_y = std::sin(cam.yaw);
            const float cos_y = std::cos(cam.yaw);
            if (keys[SDL_SCANCODE_W] || keys[SDL_SCANCODE_UP])    { cam.target.x -= sin_y * pan_speed; cam.target.z -= cos_y * pan_speed; }
            if (keys[SDL_SCANCODE_S] || keys[SDL_SCANCODE_DOWN])  { cam.target.x += sin_y * pan_speed; cam.target.z += cos_y * pan_speed; }
            if (keys[SDL_SCANCODE_A] || keys[SDL_SCANCODE_LEFT])  { cam.target.x -= cos_y * pan_speed; cam.target.z += sin_y * pan_speed; }
            if (keys[SDL_SCANCODE_D] || keys[SDL_SCANCODE_RIGHT]) { cam.target.x += cos_y * pan_speed; cam.target.z -= sin_y * pan_speed; }
        }

        // Poll live snapshot stream from opents4_pyboot.
        if (!client.is_connected() && (now - last_reconnect) > 1000) {
            last_reconnect = now;
            client.connect_localhost(opts.connect_port);
        }
        client.poll_lines(lines);
        for (const auto& line : lines) {
            if (protocol::apply_snapshot_line(line, pending_snap)) {
                live_snap = pending_snap;
                if (!live_snap.active_sims.empty() && hud.selected_sim_idx >= live_snap.active_sims.size()) {
                    hud.selected_sim_idx = 0;
                }
            }
        }

        // Auto-frame the camera onto the exact lot centroid once objects arrive.
        if (!framed_lot && !live_snap.lot_objects.empty()) {
            float sx = 0.0f, sy = 0.0f, sz = 0.0f;
            for (const auto& obj : live_snap.lot_objects) {
                sx += obj.x; sy += obj.y; sz += obj.z;
            }
            const float inv = 1.0f / static_cast<float>(live_snap.lot_objects.size());
            cam.target = {sx * inv, std::max(0.5f, sy * inv), sz * inv};
            cam.distance = 32.0f;
            framed_lot = true;
            std::cout << "[OpenTS4 Live] Framed lot '" << live_snap.household_name
                      << "' (" << live_snap.lot_objects.size() << " objects)\n";
        }

        // Auto-transition from Loading screen to Main Menu after brief splash once lot arrives.
        if (hud.screen == ViewerScreen::Loading && framed_lot && (now - start_ms) > 1800) {
            hud.screen = ViewerScreen::MainMenu;
        }

        draws.clear();
        const float* bg = (hud.screen == ViewerScreen::Loading) ? load_bg : sky_rgb;
        render::OrbitCamera active_cam = cam;

        if (hud.screen == ViewerScreen::Loading) {
            // Centered spinning 3D green plumbob diamond!
            active_cam.target = {0.0f, 0.0f, 0.0f};
            active_cam.yaw = 0.0f;
            active_cam.pitch = 0.12f;
            active_cam.distance = 2.4f;
            render::GpuDrawCall pdc{};
            pdc.mesh = &cache.plumbob_mesh();
            const float spin = static_cast<float>(now) * 0.0022f;
            render::make_trs_matrix(0.0f, 0.0f, 0.0f, 0.0f, std::sin(spin * 0.5f), 0.0f, std::cos(spin * 0.5f), 1.65f, pdc.model);
            pdc.tint[0] = 0.22f; pdc.tint[1] = 0.95f; pdc.tint[2] = 0.34f; pdc.tint[3] = 1.0f;
            draws.push_back(pdc);
        } else {
            if (hud.screen == ViewerScreen::MainMenu && !dragging) {
                cam.orbit(0.0025f, 0.0f);
            }
            if (hud.show_ground) {
                render::GpuDrawCall gd{};
                gd.mesh = &cache.ground_plane();
                render::make_trs_matrix(cam.target.x, 0.0f, cam.target.z, 0, 0, 0, 1, 1.0f, gd.model);
                gd.tint[0] = 0.30f; gd.tint[1] = 0.50f; gd.tint[2] = 0.25f; gd.tint[3] = 1.0f;
                gd.double_sided = true;
                draws.push_back(gd);
            }
            if (live_snap.zone_id != 0 && live_snap.zone_id != arch_zone_id) {
                load_lot_architecture(live_snap.zone_id);
            }
            if (has_lot_arch) {
                if (arch_built_level != hud.max_floor_level) {
                    assets::ArchitectureMesh wmesh, fmesh;
                    assets::build_architecture_mesh(lot_arch, hud.max_floor_level, wmesh, fmesh);
                    gpu.destroy_mesh(arch_wall_mesh);
                    gpu.destroy_mesh(arch_floor_mesh);
                    std::string uerr;
                    if (!wmesh.positions.empty() && !wmesh.indices.empty()) {
                        std::vector<render::GpuVertex> wv;
                        render::pack_gpu_vertices(wmesh.positions, wmesh.uvs, wmesh.indices, wv);
                        (void)gpu.upload_mesh(wv, wmesh.indices, arch_wall_mesh, uerr);
                    }
                    if (!fmesh.positions.empty() && !fmesh.indices.empty()) {
                        std::vector<render::GpuVertex> fv;
                        render::pack_gpu_vertices(fmesh.positions, fmesh.uvs, fmesh.indices, fv);
                        (void)gpu.upload_mesh(fv, fmesh.indices, arch_floor_mesh, uerr);
                    }
                    arch_built_level = hud.max_floor_level;
                }
                if (arch_floor_mesh.vbuf) {
                    render::GpuDrawCall fd{};
                    fd.mesh = &arch_floor_mesh;
                    render::make_trs_matrix(0.0f, 0.01f, 0.0f, 0, 0, 0, 1, 1.0f, fd.model);
                    fd.tint[0] = 0.80f; fd.tint[1] = 0.76f; fd.tint[2] = 0.69f; fd.tint[3] = 1.0f;
                    fd.double_sided = true;
                    fd.wireframe = hud.show_wire;
                    draws.push_back(fd);
                }
                if (arch_wall_mesh.vbuf) {
                    render::GpuDrawCall wd{};
                    wd.mesh = &arch_wall_mesh;
                    render::make_trs_matrix(0.0f, 0.0f, 0.0f, 0, 0, 0, 1, 1.0f, wd.model);
                    wd.tint[0] = 0.90f; wd.tint[1] = 0.88f; wd.tint[2] = 0.84f; wd.tint[3] = 1.0f;
                    wd.double_sided = !hud.cull_backfaces;
                    wd.wireframe = hud.show_wire;
                    draws.push_back(wd);
                }
            }
            for (const auto& obj : live_snap.lot_objects) {
                if (obj.level > hud.max_floor_level) continue;
                const auto& model = cache.get_or_load(gpu, obj.guid);
                const float sc = (obj.scale > 0.05f && obj.scale < 10.0f) ? obj.scale : 1.0f;
                float trs[16];
                render::make_trs_matrix(obj.x, obj.y, obj.z, obj.qx, obj.qy, obj.qz, obj.qw, sc, trs);

                if (model.resolved) {
                    for (const auto& sm : model.submeshes) {
                        render::GpuDrawCall dc{};
                        dc.mesh = &sm.mesh;
                        dc.texture = sm.texture;
                        dc.normal_texture = sm.normal_texture;
                        dc.specular_texture = sm.specular_texture;
                        std::copy(trs, trs + 16, dc.model);
                        dc.tint[0] = sm.tint.x; dc.tint[1] = sm.tint.y; dc.tint[2] = sm.tint.z; dc.tint[3] = 1.0f;
                        dc.alpha_cutout = sm.alpha_cutout;
                        dc.double_sided = !hud.cull_backfaces;
                        dc.wireframe = hud.show_wire;
                        draws.push_back(dc);
                    }
                } else {
                    render::GpuDrawCall dc{};
                    dc.mesh = &cache.fallback_cube();
                    render::make_trs_matrix(obj.x, obj.y, obj.z, obj.qx, obj.qy, obj.qz, obj.qw, 0.45f * sc, dc.model);
                    dc.tint[0] = 0.88f; dc.tint[1] = 0.65f; dc.tint[2] = 0.36f; dc.tint[3] = 1.0f;
                    dc.wireframe = true;
                    draws.push_back(dc);
                }
            }

            const float bob = std::sin(static_cast<float>(now) * 0.004f) * 0.12f;
            for (size_t i = 0; i < live_snap.active_sims.size(); ++i) {
                const auto& sim = live_snap.active_sims[i];
                const bool is_sel = (i == hud.selected_sim_idx);

                bool drew_parts = false;
                for (uint64_t part_id : sim.casp_parts) {
                    const render::CachedCaspPart* part = cache.get_or_load_casp_part(gpu, part_id);
                    if (!part) continue;
                    render::GpuDrawCall sdc{};
                    sdc.mesh = &part->mesh;
                    sdc.texture = part->texture;
                    sdc.alpha_cutout = part->alpha_cutout;
                    render::make_trs_matrix(sim.x, sim.y, sim.z, 0, 0, 0, 1, 1.0f, sdc.model);
                    if (part->texture) {
                        sdc.tint[0] = 1.0f; sdc.tint[1] = 1.0f; sdc.tint[2] = 1.0f;
                    } else if (is_sel) {
                        sdc.tint[0] = 0.95f; sdc.tint[1] = 0.72f; sdc.tint[2] = 0.86f;
                    } else {
                        sdc.tint[0] = 0.84f; sdc.tint[1] = 0.74f; sdc.tint[2] = 0.66f;
                    }
                    sdc.tint[3] = 1.0f;
                    sdc.double_sided = true;
                    draws.push_back(sdc);
                    drew_parts = true;
                }
                if (!drew_parts) {
                    render::GpuDrawCall sdc{};
                    sdc.mesh = &cache.sim_body_mesh();
                    render::make_trs_matrix(sim.x, sim.y, sim.z, 0, 0, 0, 1, 1.0f, sdc.model);
                    if (!cache.has_real_sim_body()) {
                        sdc.model[0] *= 0.45f;
                        sdc.model[5] *= 1.70f;
                        sdc.model[10] *= 0.32f;
                    }
                    if (is_sel) { sdc.tint[0] = 0.95f; sdc.tint[1] = 0.65f; sdc.tint[2] = 0.88f; }
                    else        { sdc.tint[0] = 0.82f; sdc.tint[1] = 0.72f; sdc.tint[2] = 0.64f; }
                    sdc.tint[3] = 1.0f;
                    draws.push_back(sdc);
                }

                render::GpuDrawCall pdc{};
                pdc.mesh = &cache.plumbob_mesh();
                const float spin = static_cast<float>(now) * 0.002f;
                render::make_trs_matrix(
                    sim.x, sim.y + 2.35f + bob, sim.z,
                    0.0f, std::sin(spin * 0.5f), 0.0f, std::cos(spin * 0.5f),
                    is_sel ? 1.15f : 0.70f, pdc.model);
                if (is_sel) { pdc.tint[0] = 0.22f; pdc.tint[1] = 0.95f; pdc.tint[2] = 0.35f; }
                else        { pdc.tint[0] = 0.35f; pdc.tint[1] = 0.65f; pdc.tint[2] = 0.45f; }
                pdc.tint[3] = 1.0f;
                draws.push_back(pdc);
            }
        }

        build_hud_overlay(
            ui_batch, hud, live_snap, cache.stbl_tips(),
            cache.resolved_count(), cache.missed_count(), cache.texture_count(),
            now, vw, vh);
        gpu.render_frame(active_cam, draws, bg, sun_dir, 0.1f, 600.0f, &ui_batch);

        if (now - last_title_ms > 400) {
            last_title_ms = now;
            const std::string title =
                "The Sims 4 — " + live_snap.household_name
                + " (" + std::to_string(cache.resolved_count()) + " models, "
                + std::to_string(cache.texture_count()) + " textures)";
            SDL_SetWindowTitle(window, title.c_str());
        }
    }

    audio_engine.shutdown();
    gpu.destroy_mesh(arch_wall_mesh);
    gpu.destroy_mesh(arch_floor_mesh);
    cache.shutdown(gpu);
    gpu.shutdown();
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}

} // namespace opents4::viewer
