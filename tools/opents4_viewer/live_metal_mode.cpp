// tools/opents4_viewer/live_metal_mode.cpp
//
// Metal (SDL_GPU) live lot renderer connecting to opents4_pyboot over localhost TCP.
// Also sends lightweight two-way control commands (PAUSE / SPEED / SELECT_SIM / MOVE_TO)
// back to the Python server when supported.

#include "live_metal_mode.hpp"

#include "protocol/live_snapshot.hpp"
#include "protocol/tcp_line_client.hpp"
#include "render/camera.hpp"
#include "render/gpu_renderer.hpp"
#include "render/lot_asset_cache.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <string>
#include <vector>

namespace opents4::viewer {

int run_live_metal_viewer(const LiveMetalOptions& opts) {
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::cerr << "SDL_Init failed: " << SDL_GetError() << '\n';
        return 1;
    }

    SDL_Window* window = SDL_CreateWindow(
        "OpenTS4 Live Metal Lot Viewer — Connecting...",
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
        }
    }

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

    bool running = true;
    bool dragging = false;
    bool framed_lot = false;
    bool show_wire = false;
    bool cull_backfaces = false;
    bool show_ground = true;
    int max_floor_level = 99; // 99 = show all floors
    int clock_speed = 1;
    size_t selected_sim_idx = 0;
    uint64_t last_ticks = SDL_GetTicks();
    uint64_t last_reconnect = 0;
    uint64_t last_title_ms = 0;

    std::vector<render::GpuDrawCall> draws;
    draws.reserve(1024);

    // Warm daylight sky + sunlight direction (B4 baseline).
    const float sky_rgb[3] = {0.48f, 0.68f, 0.90f};
    const float sun_dir[3] = {0.50f, 0.82f, 0.28f};

    while (running) {
        const uint64_t now = SDL_GetTicks();
        const float dt = std::min(0.1f, static_cast<float>(now - last_ticks) / 1000.0f);
        last_ticks = now;

        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_EVENT_QUIT) {
                running = false;
            } else if (ev.type == SDL_EVENT_KEY_DOWN) {
                const SDL_Keycode k = ev.key.key;
                if (k == SDLK_ESCAPE || k == SDLK_Q) running = false;
                else if (k == SDLK_TAB && !live_snap.active_sims.empty()) {
                    selected_sim_idx = (selected_sim_idx + 1) % live_snap.active_sims.size();
                    client.send_line("SELECT_SIM\t" + std::to_string(live_snap.active_sims[selected_sim_idx].id));
                } else if (k == SDLK_F) show_wire = !show_wire;
                else if (k == SDLK_B) cull_backfaces = !cull_backfaces;
                else if (k == SDLK_G) show_ground = !show_ground;
                else if (k == SDLK_PAGEUP) max_floor_level = (max_floor_level >= 5) ? 99 : (max_floor_level + 1);
                else if (k == SDLK_PAGEDOWN) max_floor_level = (max_floor_level > 10) ? 1 : std::max(-1, max_floor_level - 1);
                else if (k == SDLK_L) max_floor_level = 99;
                else if (k == SDLK_SPACE) {
                    clock_speed = (clock_speed == 0) ? 1 : 0;
                    client.send_line("SPEED\t" + std::to_string(clock_speed));
                } else if (k == SDLK_1) { clock_speed = 1; client.send_line("SPEED\t1"); }
                else if (k == SDLK_2) { clock_speed = 2; client.send_line("SPEED\t2"); }
                else if (k == SDLK_3) { clock_speed = 3; client.send_line("SPEED\t3"); }
            } else if (ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN && ev.button.button == SDL_BUTTON_LEFT) {
                dragging = true;
            } else if (ev.type == SDL_EVENT_MOUSE_BUTTON_UP && ev.button.button == SDL_BUTTON_LEFT) {
                dragging = false;
            } else if (ev.type == SDL_EVENT_MOUSE_MOTION && dragging) {
                cam.orbit(-ev.motion.xrel * 0.007f, ev.motion.yrel * 0.007f);
            } else if (ev.type == SDL_EVENT_MOUSE_WHEEL) {
                cam.zoom(-ev.wheel.y * 2.0f);
            }
        }

        // Smooth WASD / arrow camera panning in camera XZ basis.
        const bool* keys = SDL_GetKeyboardState(nullptr);
        const float pan_speed = 18.0f * dt * std::max(0.5f, cam.distance / 28.0f);
        const float sin_y = std::sin(cam.yaw);
        const float cos_y = std::cos(cam.yaw);
        if (keys[SDL_SCANCODE_W] || keys[SDL_SCANCODE_UP])    { cam.target.x -= sin_y * pan_speed; cam.target.z -= cos_y * pan_speed; }
        if (keys[SDL_SCANCODE_S] || keys[SDL_SCANCODE_DOWN])  { cam.target.x += sin_y * pan_speed; cam.target.z += cos_y * pan_speed; }
        if (keys[SDL_SCANCODE_A] || keys[SDL_SCANCODE_LEFT])  { cam.target.x -= cos_y * pan_speed; cam.target.z += sin_y * pan_speed; }
        if (keys[SDL_SCANCODE_D] || keys[SDL_SCANCODE_RIGHT]) { cam.target.x += cos_y * pan_speed; cam.target.z -= sin_y * pan_speed; }

        // Poll live snapshot stream from opents4_pyboot.
        if (!client.is_connected() && (now - last_reconnect) > 1000) {
            last_reconnect = now;
            client.connect_localhost(opts.connect_port);
        }
        client.poll_lines(lines);
        for (const auto& line : lines) {
            if (protocol::apply_snapshot_line(line, pending_snap)) {
                live_snap = pending_snap;
                if (!live_snap.active_sims.empty() && selected_sim_idx >= live_snap.active_sims.size()) {
                    selected_sim_idx = 0;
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
                      << "' (" << live_snap.lot_objects.size() << " objects, center="
                      << cam.target.x << ", " << cam.target.y << ", " << cam.target.z << ")\n";
        }

        draws.clear();

        // Ground grass horizon plane centered under the lot camera.
        if (show_ground) {
            render::GpuDrawCall gd{};
            gd.mesh = &cache.ground_plane();
            render::make_trs_matrix(cam.target.x, 0.0f, cam.target.z, 0, 0, 0, 1, 1.0f, gd.model);
            gd.tint[0] = 0.30f; gd.tint[1] = 0.50f; gd.tint[2] = 0.25f; gd.tint[3] = 1.0f;
            gd.double_sided = true;
            draws.push_back(gd);
        }

        // Render every real placed object using its cached MODL/MATD/DST + quaternion transform.
        size_t drawn_objs = 0;
        for (const auto& obj : live_snap.lot_objects) {
            if (obj.level > max_floor_level) continue;
            const auto& model = cache.get_or_load(gpu, obj.guid);
            const float sc = (obj.scale > 0.05f && obj.scale < 10.0f) ? obj.scale : 1.0f;
            float trs[16];
            render::make_trs_matrix(obj.x, obj.y, obj.z, obj.qx, obj.qy, obj.qz, obj.qw, sc, trs);

            if (model.resolved) {
                for (const auto& sm : model.submeshes) {
                    render::GpuDrawCall dc{};
                    dc.mesh = &sm.mesh;
                    dc.texture = sm.texture;
                    std::copy(trs, trs + 16, dc.model);
                    dc.tint[0] = sm.tint.x; dc.tint[1] = sm.tint.y; dc.tint[2] = sm.tint.z; dc.tint[3] = 1.0f;
                    dc.alpha_cutout = sm.alpha_cutout;
                    dc.double_sided = !cull_backfaces;
                    dc.wireframe = show_wire;
                    draws.push_back(dc);
                }
            } else {
                // Clean floor-colored fallback cube for unresolved DLC/invisible jigs.
                render::GpuDrawCall dc{};
                dc.mesh = &cache.fallback_cube();
                render::make_trs_matrix(obj.x, obj.y, obj.z, obj.qx, obj.qy, obj.qz, obj.qw, 0.45f * sc, dc.model);
                if (obj.level < 0)      { dc.tint[0] = 0.30f; dc.tint[1] = 0.48f; dc.tint[2] = 0.85f; }
                else if (obj.level == 0){ dc.tint[0] = 0.88f; dc.tint[1] = 0.65f; dc.tint[2] = 0.36f; }
                else                    { dc.tint[0] = 0.48f; dc.tint[1] = 0.82f; dc.tint[2] = 0.92f; }
                dc.tint[3] = 1.0f;
                dc.double_sided = !cull_backfaces;
                dc.wireframe = true;
                draws.push_back(dc);
            }
            ++drawn_objs;
        }

        // Render all real Sims from the active household + floating plumbob on selected Sim.
        const float bob = std::sin(static_cast<float>(now) * 0.004f) * 0.12f;
        for (size_t i = 0; i < live_snap.active_sims.size(); ++i) {
            const auto& sim = live_snap.active_sims[i];
            const bool is_sel = (i == selected_sim_idx);

            render::GpuDrawCall sdc{};
            sdc.mesh = &cache.fallback_cube();
            render::make_trs_matrix(sim.x, sim.y, sim.z, 0, 0, 0, 1, 1.0f, sdc.model);
            // Stretch unit cube into humanoid proportions (0.45m x 1.70m x 0.32m).
            sdc.model[0] *= 0.45f;
            sdc.model[5] *= 1.70f;
            sdc.model[10] *= 0.32f;
            if (is_sel) { sdc.tint[0] = 0.95f; sdc.tint[1] = 0.45f; sdc.tint[2] = 0.86f; }
            else        { sdc.tint[0] = 0.45f; sdc.tint[1] = 0.76f; sdc.tint[2] = 0.98f; }
            sdc.tint[3] = 1.0f;
            draws.push_back(sdc);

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

        gpu.render_frame(cam, draws, sky_rgb, sun_dir, 0.1f, 600.0f);

        // Update window title at ~4Hz with rich live stats.
        if (now - last_title_ms > 250) {
            last_title_ms = now;
            std::string sim_lbl = live_snap.active_sims.empty() ? "Waiting..." : (
                live_snap.active_sims[selected_sim_idx].first_name + " " +
                live_snap.active_sims[selected_sim_idx].last_name);
            const std::string fl = (max_floor_level > 10) ? "ALL" : std::to_string(max_floor_level);
            const std::string title =
                "OpenTS4 Metal LIVE | " + live_snap.zone_state
                + " | " + live_snap.household_name
                + " | Active: " + sim_lbl
                + " | Objs: " + std::to_string(drawn_objs)
                + " (MODL=" + std::to_string(cache.resolved_count())
                + " miss=" + std::to_string(cache.missed_count())
                + " tex=" + std::to_string(cache.texture_count()) + ")"
                + " | Floor: " + fl
                + " | Spd: " + std::to_string(clock_speed);
            SDL_SetWindowTitle(window, title.c_str());
        }
    }

    cache.shutdown(gpu);
    gpu.shutdown();
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}

} // namespace opents4::viewer
