// tools/opents4_viewer/main.cpp
//
// Interactive SDL3 wireframe viewer driven by a live ServerClock, Distributor,
// and OmegaBus loop (Milestone 7). Rendered Sim coordinates come straight
// from decoded protobuf messages emitted over OmegaBus.
// Controls:
//   Left-drag : orbit camera
//   Scroll    : zoom in/out
//   Tab       : cycle active Sim (when --connect is used)
//   Space     : pause / resume ServerClock
//   1 / 2 / 3 : Normal / Fast / Ultra speed
//   R         : reverse Sim target between (1,2) and (9,2)
//   --connect : TCP port served by opents4_pyboot --serve-port
//   Esc / Q   : quit

#include "live_metal_mode.hpp"
#include "protocol/live_snapshot.hpp"
#include "protocol/omega_bus.hpp"
#include "protocol/proto_wire.hpp"
#include "protocol/tcp_line_client.hpp"
#include "render/camera.hpp"
#include "sim/clock.hpp"
#include "sim/distributor.hpp"
#include "world/zone.hpp"

#include <SDL3/SDL.h>

#include <cstdint>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>

namespace {

inline float bits_to_float(uint32_t bits) noexcept {
    float v = 0.0f;
    std::memcpy(&v, &bits, sizeof(v));
    return v;
}

void draw_line_3d(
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

void draw_box_3d(
    SDL_Renderer* renderer,
    const opents4::render::OrbitCamera& cam,
    float w,
    float h,
    const opents4::core::Rect2D& r,
    float y0,
    float y1
) {
    const opents4::core::Vec3 p0{r.min_x, y0, r.min_z};
    const opents4::core::Vec3 p1{r.max_x, y0, r.min_z};
    const opents4::core::Vec3 p2{r.max_x, y0, r.max_z};
    const opents4::core::Vec3 p3{r.min_x, y0, r.max_z};
    const opents4::core::Vec3 q0{r.min_x, y1, r.min_z};
    const opents4::core::Vec3 q1{r.max_x, y1, r.min_z};
    const opents4::core::Vec3 q2{r.max_x, y1, r.max_z};
    const opents4::core::Vec3 q3{r.min_x, y1, r.max_z};

    draw_line_3d(renderer, cam, w, h, p0, p1);
    draw_line_3d(renderer, cam, w, h, p1, p2);
    draw_line_3d(renderer, cam, w, h, p2, p3);
    draw_line_3d(renderer, cam, w, h, p3, p0);

    draw_line_3d(renderer, cam, w, h, q0, q1);
    draw_line_3d(renderer, cam, w, h, q1, q2);
    draw_line_3d(renderer, cam, w, h, q2, q3);
    draw_line_3d(renderer, cam, w, h, q3, q0);

    draw_line_3d(renderer, cam, w, h, p0, q0);
    draw_line_3d(renderer, cam, w, h, p1, q1);
    draw_line_3d(renderer, cam, w, h, p2, q2);
    draw_line_3d(renderer, cam, w, h, p3, q3);
}

} // namespace

int main(int argc, char** argv) {
    int connect_port = 0;
    std::string app_dir;
    std::string packs_dir;
    std::string save_path;
    bool legacy_wireframe = false;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--connect" && i + 1 < argc) {
            connect_port = std::stoi(argv[++i]);
        } else if (arg == "--app-dir" && i + 1 < argc) {
            app_dir = argv[++i];
        } else if (arg == "--packs-dir" && i + 1 < argc) {
            packs_dir = argv[++i];
        } else if (arg == "--save" && i + 1 < argc) {
            save_path = argv[++i];
        } else if (arg == "--wireframe") {
            legacy_wireframe = true;
        }
    }

    // Default startup launches the full Metal GameState pipeline with zero CLI args.
    if (!legacy_wireframe) {
        opents4::viewer::LiveMetalOptions opts{};
        opts.connect_port = connect_port;
        opts.app_dir = app_dir;
        opts.packs_dir = packs_dir;
        opts.save_path = save_path;
        return opents4::viewer::run_live_metal_viewer(opts);
    }

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::cerr << "SDL_Init failed: " << SDL_GetError() << '\n';
        return 1;
    }

    const char* title = connect_port > 0
        ? "OpenTS4 Live TS4 Session (Real Maxis Python + SDL3)"
        : "OpenTS4 Live Sim Viewer (SDL3)";
    SDL_Window* window = SDL_CreateWindow(title, 1180, 760, SDL_WINDOW_RESIZABLE);
    if (!window) {
        std::cerr << "SDL_CreateWindow failed: " << SDL_GetError() << '\n';
        SDL_Quit();
        return 1;
    }

    SDL_Renderer* renderer = SDL_CreateRenderer(window, nullptr);
    if (!renderer) {
        std::cerr << "SDL_CreateRenderer failed: " << SDL_GetError() << '\n';
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    // World + protocol + simulation stack.
    opents4::world::Zone zone(1, 1, 12, 12);
    for (int z = 0; z <= 12; ++z) {
        for (int x = 0; x <= 12; ++x) {
            zone.terrain().set_height(x, z, (x >= 8 && z >= 8) ? 0.8f : 0.0f);
        }
    }
    const opents4::world::Footprint wall{1, {5.0f, 0.0f, 6.0f, 8.0f}, true, true};
    const opents4::world::Footprint table{2, {2.0f, 5.0f, 4.0f, 7.0f}, true, false};
    zone.place_object(wall);
    zone.place_object(table);

    opents4::protocol::OmegaBus omega;
    opents4::core::Vec3 rendered_sim_pos{1.5f, 0.0f, 2.5f};

    // Client-side subscriber decoding protobuf transforms straight from OmegaBus.
    omega.subscribe(opents4::sim::kMsgEntityTransformUpdate, [&](const opents4::protocol::OmegaMessage& msg) {
        opents4::protocol::ProtoReader reader(msg.payload);
        opents4::protocol::ProtoField f;
        std::string err;
        while (reader.read_next(f, err)) {
            if (f.field_number == 2) rendered_sim_pos.x = bits_to_float(f.fixed32_value);
            else if (f.field_number == 3) rendered_sim_pos.y = bits_to_float(f.fixed32_value);
            else if (f.field_number == 4) rendered_sim_pos.z = bits_to_float(f.fixed32_value);
        }
    });

    opents4::sim::ServerClock clock;
    opents4::sim::Distributor distributor(zone, omega);
    constexpr uint64_t kSimId = 42;
    const opents4::world::GridCell cell_a{1, 2};
    const opents4::world::GridCell cell_b{9, 2};
    bool heading_to_b = true;
    distributor.spawn_sim(kSimId, cell_a);
    distributor.command_move_to(kSimId, cell_b);

    opents4::render::OrbitCamera camera;
    camera.target = {6.0f, 0.5f, 6.0f};
    camera.distance = 22.0f;

    opents4::protocol::TcpLineClient live_client;
    opents4::protocol::LiveSnapshot live_snap;
    opents4::protocol::LiveSnapshot pending_snap;
    std::vector<std::string> net_lines;
    size_t selected_sim_idx = 0;
    if (connect_port > 0) {
        if (live_client.connect_localhost(connect_port)) {
            std::cout << "[OpenTS4 Viewer] Connected to opents4_pyboot on 127.0.0.1:" << connect_port << '\n';
        } else {
            std::cout << "[OpenTS4 Viewer] Waiting for opents4_pyboot on 127.0.0.1:" << connect_port << "...\n";
        }
    }

    bool running = true;
    bool dragging = false;
    uint64_t last_ticks = SDL_GetTicks();
    uint64_t last_reconnect = 0;

    while (running) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_EVENT_QUIT) {
                running = false;
            } else if (ev.type == SDL_EVENT_KEY_DOWN) {
                if (ev.key.key == SDLK_ESCAPE || ev.key.key == SDLK_Q) {
                    running = false;
                } else if (ev.key.key == SDLK_TAB && !live_snap.active_sims.empty()) {
                    selected_sim_idx = (selected_sim_idx + 1) % live_snap.active_sims.size();
                } else if (ev.key.key == SDLK_SPACE) {
                    clock.set_speed(clock.is_paused() ? opents4::sim::ClockSpeed::Normal
                                                      : opents4::sim::ClockSpeed::Paused);
                } else if (ev.key.key == SDLK_1) {
                    clock.set_speed(opents4::sim::ClockSpeed::Normal);
                } else if (ev.key.key == SDLK_2) {
                    clock.set_speed(opents4::sim::ClockSpeed::Fast);
                } else if (ev.key.key == SDLK_3) {
                    clock.set_speed(opents4::sim::ClockSpeed::Ultra);
                } else if (ev.key.key == SDLK_R) {
                    heading_to_b = !heading_to_b;
                    distributor.command_move_to(kSimId, heading_to_b ? cell_b : cell_a);
                }
            } else if (ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN && ev.button.button == SDL_BUTTON_LEFT) {
                dragging = true;
            } else if (ev.type == SDL_EVENT_MOUSE_BUTTON_UP && ev.button.button == SDL_BUTTON_LEFT) {
                dragging = false;
            } else if (ev.type == SDL_EVENT_MOUSE_MOTION && dragging) {
                camera.orbit(-ev.motion.xrel * 0.008f, ev.motion.yrel * 0.008f);
            } else if (ev.type == SDL_EVENT_MOUSE_WHEEL) {
                camera.zoom(-ev.wheel.y * 1.5f);
            }
        }

        const uint64_t now = SDL_GetTicks();
        const float real_dt = static_cast<float>(now - last_ticks) / 1000.0f;
        last_ticks = now;

        // Poll live Maxis Python simulation stream when --connect is set.
        if (connect_port > 0) {
            if (!live_client.is_connected() && (now - last_reconnect) > 1000) {
                last_reconnect = now;
                live_client.connect_localhost(connect_port);
            }
            live_client.poll_lines(net_lines);
            for (const auto& line : net_lines) {
                if (opents4::protocol::apply_snapshot_line(line, pending_snap)) {
                    live_snap = pending_snap;
                    if (!live_snap.active_sims.empty() && selected_sim_idx >= live_snap.active_sims.size()) {
                        selected_sim_idx = 0;
                    }
                }
            }
        }

        const float sim_dt = clock.advance(real_dt);
        distributor.tick(sim_dt);

        // Auto-ping-pong between A and B so the demo lot stays alive.
        const auto* sim = distributor.find_sim(kSimId);
        if (sim && sim->path_index >= sim->path.size()) {
            heading_to_b = !heading_to_b;
            distributor.command_move_to(kSimId, heading_to_b ? cell_b : cell_a);
        }

        int win_w = 1024;
        int win_h = 680;
        SDL_GetRenderOutputSize(renderer, &win_w, &win_h);
        const float fw = static_cast<float>(win_w);
        const float fh = static_cast<float>(win_h);

        SDL_SetRenderDrawColor(renderer, 20, 24, 32, 255);
        SDL_RenderClear(renderer);

        // Terrain grid.
        SDL_SetRenderDrawColor(renderer, 65, 85, 110, 255);
        for (int x = 0; x <= 12; ++x) {
            for (int z = 0; z < 12; ++z) {
                draw_line_3d(renderer, camera, fw, fh,
                             {static_cast<float>(x), zone.terrain().get_height(x, z), static_cast<float>(z)},
                             {static_cast<float>(x), zone.terrain().get_height(x, z + 1), static_cast<float>(z + 1)});
            }
        }
        for (int z = 0; z <= 12; ++z) {
            for (int x = 0; x < 12; ++x) {
                draw_line_3d(renderer, camera, fw, fh,
                             {static_cast<float>(x), zone.terrain().get_height(x, z), static_cast<float>(z)},
                             {static_cast<float>(x + 1), zone.terrain().get_height(x + 1, z), static_cast<float>(z)});
            }
        }

        // Wall (amber) and table (cyan).
        SDL_SetRenderDrawColor(renderer, 240, 175, 70, 255);
        draw_box_3d(renderer, camera, fw, fh, wall.rect, 0.0f, 3.0f);
        SDL_SetRenderDrawColor(renderer, 90, 200, 235, 255);
        draw_box_3d(renderer, camera, fw, fh, table.rect, 0.0f, 0.9f);

        // Active A* route (bright green).
        if (sim) {
            SDL_SetRenderDrawColor(renderer, 95, 235, 125, 255);
            for (size_t i = 1; i < sim->path.size(); ++i) {
                const float ax = static_cast<float>(sim->path[i - 1].x) + 0.5f;
                const float az = static_cast<float>(sim->path[i - 1].z) + 0.5f;
                const float bx = static_cast<float>(sim->path[i].x) + 0.5f;
                const float bz = static_cast<float>(sim->path[i].z) + 0.5f;
                draw_line_3d(renderer, camera, fw, fh,
                             {ax, zone.terrain().sample_height(ax, az) + 0.15f, az},
                             {bx, zone.terrain().sample_height(bx, bz) + 0.15f, bz});
            }
        }

        // Helper to draw a Sim box + plumbob + floating name label.
        auto draw_sim_marker = [&](const opents4::core::Vec3& pos, bool selected, const std::string& label) {
            const opents4::core::Rect2D sim_box{
                pos.x - 0.25f, pos.z - 0.25f,
                pos.x + 0.25f, pos.z + 0.25f,
            };
            if (selected) {
                SDL_SetRenderDrawColor(renderer, 255, 115, 225, 255);
            } else {
                SDL_SetRenderDrawColor(renderer, 115, 195, 255, 255);
            }
            draw_box_3d(renderer, camera, fw, fh, sim_box, pos.y, pos.y + 1.7f);

            const float py = pos.y + 2.35f;
            const opents4::core::Vec3 top{pos.x, py + 0.35f, pos.z};
            const opents4::core::Vec3 bot{pos.x, py - 0.35f, pos.z};
            const opents4::core::Vec3 mx{pos.x + 0.18f, py, pos.z};
            const opents4::core::Vec3 nx{pos.x - 0.18f, py, pos.z};
            const opents4::core::Vec3 mz{pos.x, py, pos.z + 0.18f};
            const opents4::core::Vec3 nz{pos.x, py, pos.z - 0.18f};
            if (selected) {
                SDL_SetRenderDrawColor(renderer, 60, 245, 95, 255);
            } else {
                SDL_SetRenderDrawColor(renderer, 80, 145, 105, 180);
            }
            draw_line_3d(renderer, camera, fw, fh, top, mx);
            draw_line_3d(renderer, camera, fw, fh, top, nx);
            draw_line_3d(renderer, camera, fw, fh, top, mz);
            draw_line_3d(renderer, camera, fw, fh, top, nz);
            draw_line_3d(renderer, camera, fw, fh, bot, mx);
            draw_line_3d(renderer, camera, fw, fh, bot, nx);
            draw_line_3d(renderer, camera, fw, fh, bot, mz);
            draw_line_3d(renderer, camera, fw, fh, bot, nz);

            if (!label.empty()) {
                const auto lp = camera.project({pos.x, py + 0.6f, pos.z}, fw, fh);
                if (lp.visible) {
                    SDL_SetRenderDrawColor(renderer, 235, 245, 255, 255);
                    SDL_RenderDebugText(renderer, lp.x - static_cast<float>(label.size()) * 4.0f, lp.y, label.c_str());
                }
            }
        };

        if (connect_port > 0 && !live_snap.active_sims.empty()) {
            // Auto-frame the camera onto the real Connor house objects once received.
            static bool framed_live_lot = false;
            if (!framed_live_lot && !live_snap.lot_objects.empty()) {
                float sx = 0.0f, sy = 0.0f, sz = 0.0f;
                for (const auto& obj : live_snap.lot_objects) {
                    sx += obj.x; sy += obj.y; sz += obj.z;
                }
                const float inv = 1.0f / static_cast<float>(live_snap.lot_objects.size());
                camera.target = {sx * inv, sy * inv, sz * inv};
                camera.distance = 36.0f;
                framed_live_lot = true;
            }

            // Render every real placed furniture/object from ZoneObjectData (color-coded by floor).
            for (const auto& obj : live_snap.lot_objects) {
                const float hs = 0.35f * std::max(0.4f, std::min(2.5f, obj.scale));
                const opents4::core::Rect2D obox{obj.x - hs, obj.z - hs, obj.x + hs, obj.z + hs};
                if (obj.level < 0) SDL_SetRenderDrawColor(renderer, 70, 120, 210, 200);
                else if (obj.level == 0) SDL_SetRenderDrawColor(renderer, 230, 165, 85, 220);
                else if (obj.level == 1) SDL_SetRenderDrawColor(renderer, 120, 210, 235, 220);
                else SDL_SetRenderDrawColor(renderer, 200, 165, 240, 220);
                draw_box_3d(renderer, camera, fw, fh, obox, obj.y, obj.y + 1.0f);
            }

            // Render all real Sims from the live Maxis Python household.
            for (size_t i = 0; i < live_snap.active_sims.size(); ++i) {
                const auto& ls = live_snap.active_sims[i];
                const float ty = live_snap.lot_objects.empty() ? zone.terrain().sample_height(ls.x, ls.z) : ls.y;
                draw_sim_marker({ls.x, ty, ls.z}, i == selected_sim_idx, ls.first_name);
            }

            // Top HUD bar driven by real Maxis Python state.
            SDL_SetRenderDrawColor(renderer, 12, 16, 24, 215);
            const SDL_FRect top_bar{0.0f, 0.0f, fw, 52.0f};
            SDL_RenderFillRect(renderer, &top_bar);
            SDL_SetRenderDrawColor(renderer, 95, 235, 130, 255);
            const std::string hud_line1 =
                "OpenTS4 LIVE | State: " + live_snap.zone_state
                + " | Household: " + live_snap.household_name
                + " | Sims: " + std::to_string(live_snap.total_sim_infos)
                + " | Households: " + std::to_string(live_snap.total_households)
                + " | Objects: " + std::to_string(live_snap.lot_objects.size());
            SDL_RenderDebugText(renderer, 14.0f, 12.0f, hud_line1.c_str());
            if (selected_sim_idx < live_snap.active_sims.size()) {
                const auto& sel = live_snap.active_sims[selected_sim_idx];
                const std::string hud_line2 =
                    "Active Sim [Tab]: " + sel.first_name + " " + sel.last_name
                    + " (" + sel.age + ") | " + sel.aspiration;
                SDL_SetRenderDrawColor(renderer, 220, 235, 250, 255);
                SDL_RenderDebugText(renderer, 14.0f, 30.0f, hud_line2.c_str());
            }

            // Bottom Sim skewer bar.
            const float bar_h = 44.0f;
            SDL_SetRenderDrawColor(renderer, 12, 16, 24, 215);
            const SDL_FRect bot_bar{0.0f, fh - bar_h, fw, bar_h};
            SDL_RenderFillRect(renderer, &bot_bar);
            float sx = 14.0f;
            const float card_w = std::min(140.0f, (fw - 28.0f) / static_cast<float>(live_snap.active_sims.size()) - 6.0f);
            for (size_t i = 0; i < live_snap.active_sims.size(); ++i) {
                const bool is_sel = (i == selected_sim_idx);
                const SDL_FRect card{sx, fh - bar_h + 7.0f, card_w, 30.0f};
                SDL_SetRenderDrawColor(renderer, is_sel ? 52 : 28, is_sel ? 115 : 38, is_sel ? 78 : 54, 240);
                SDL_RenderFillRect(renderer, &card);
                SDL_SetRenderDrawColor(renderer, is_sel ? 95 : 85, is_sel ? 245 : 105, is_sel ? 130 : 130, 255);
                SDL_RenderRect(renderer, &card);
                SDL_SetRenderDrawColor(renderer, 240, 248, 255, 255);
                SDL_RenderDebugText(renderer, sx + 8.0f, fh - bar_h + 18.0f,
                                    live_snap.active_sims[i].first_name.c_str());
                sx += card_w + 6.0f;
            }
        } else {
            draw_sim_marker(rendered_sim_pos, true, connect_port > 0 ? "Waiting..." : "Demo Sim");
        }

        SDL_RenderPresent(renderer);
        SDL_Delay(16);
    }

    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
