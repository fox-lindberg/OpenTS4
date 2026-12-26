// tools/opents4_viewer/main.cpp
//
// Interactive SDL3 wireframe viewer driven by a live ServerClock, Distributor,
// and OmegaBus loop (Milestone 7). Rendered Sim coordinates come straight
// from decoded protobuf messages emitted over OmegaBus.
// Controls:
//   Left-drag : orbit camera
//   Scroll    : zoom in/out
//   Space     : pause / resume ServerClock
//   1 / 2 / 3 : Normal / Fast / Ultra speed
//   R         : reverse Sim target between (1,2) and (9,2)
//   Esc / Q   : quit

#include "protocol/omega_bus.hpp"
#include "protocol/proto_wire.hpp"
#include "render/camera.hpp"
#include "sim/clock.hpp"
#include "sim/distributor.hpp"
#include "world/zone.hpp"

#include <SDL3/SDL.h>

#include <cstdint>
#include <cstring>
#include <iostream>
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

int main() {
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::cerr << "SDL_Init failed: " << SDL_GetError() << '\n';
        return 1;
    }

    SDL_Window* window = SDL_CreateWindow("OpenTS4 Live Sim Viewer (SDL3)", 1024, 680, SDL_WINDOW_RESIZABLE);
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

    bool running = true;
    bool dragging = false;
    uint64_t last_ticks = SDL_GetTicks();

    while (running) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_EVENT_QUIT) {
                running = false;
            } else if (ev.type == SDL_EVENT_KEY_DOWN) {
                if (ev.key.key == SDLK_ESCAPE || ev.key.key == SDLK_Q) {
                    running = false;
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

        // Live Sim body + plumbob marker driven strictly by OmegaBus updates.
        const opents4::core::Rect2D sim_box{
            rendered_sim_pos.x - 0.25f, rendered_sim_pos.z - 0.25f,
            rendered_sim_pos.x + 0.25f, rendered_sim_pos.z + 0.25f,
        };
        SDL_SetRenderDrawColor(renderer, 240, 100, 210, 255);
        draw_box_3d(renderer, camera, fw, fh, sim_box, rendered_sim_pos.y, rendered_sim_pos.y + 1.7f);

        // Classic green plumbob floating above the Sim.
        SDL_SetRenderDrawColor(renderer, 60, 245, 95, 255);
        const float py = rendered_sim_pos.y + 2.35f;
        const opents4::core::Vec3 top{rendered_sim_pos.x, py + 0.35f, rendered_sim_pos.z};
        const opents4::core::Vec3 bot{rendered_sim_pos.x, py - 0.35f, rendered_sim_pos.z};
        const opents4::core::Vec3 mx{rendered_sim_pos.x + 0.18f, py, rendered_sim_pos.z};
        const opents4::core::Vec3 nx{rendered_sim_pos.x - 0.18f, py, rendered_sim_pos.z};
        const opents4::core::Vec3 mz{rendered_sim_pos.x, py, rendered_sim_pos.z + 0.18f};
        const opents4::core::Vec3 nz{rendered_sim_pos.x, py, rendered_sim_pos.z - 0.18f};
        draw_line_3d(renderer, camera, fw, fh, top, mx);
        draw_line_3d(renderer, camera, fw, fh, top, nx);
        draw_line_3d(renderer, camera, fw, fh, top, mz);
        draw_line_3d(renderer, camera, fw, fh, top, nz);
        draw_line_3d(renderer, camera, fw, fh, bot, mx);
        draw_line_3d(renderer, camera, fw, fh, bot, nx);
        draw_line_3d(renderer, camera, fw, fh, bot, mz);
        draw_line_3d(renderer, camera, fw, fh, bot, nz);

        SDL_RenderPresent(renderer);
        SDL_Delay(16);
    }

    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
