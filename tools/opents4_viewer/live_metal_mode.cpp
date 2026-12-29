// tools/opents4_viewer/live_metal_mode.cpp
//
// Hardware-accelerated Metal (SDL_GPU) viewer with zero-CLI auto-discovery
// and full top-level GameState startup pipeline:
//   IntroMovie -> LoadingInitial (async DBPF mount) -> MainMenu (save select)
//   -> LoadingLot (async LDNB v3 + ZoneObjectData parse) -> InLot (Metal 3D + HUD)

#include "live_metal_mode.hpp"
#include "auto_discovery.hpp"
#include "game_state.hpp"
#include "hud_overlay.hpp"
#include "save_lot_loader.hpp"

#include "assets/architecture.hpp"
#include "assets/dbpf.hpp"
#include "assets/dbpf_writer.hpp"
#include "assets/dds.hpp"
#include "audio/audio_engine.hpp"
#include "core/hash.hpp"
#include "gfx/compacted_font.hpp"
#include "gfx/gfx_swf_shim.hpp"
#include "gfx/ruffle_host.hpp"
#include "protocol/live_snapshot.hpp"
#include "protocol/tcp_line_client.hpp"
#include "render/camera.hpp"
#include "render/gpu_renderer.hpp"
#include "render/lot_asset_cache.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <future>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace opents4::viewer {

namespace {

template <typename T>
bool future_ready(const std::future<T>& f) {
    return f.valid() && f.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
}

} // namespace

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

    audio::AudioEngine audio_engine;
    std::string aerr;
    if (!audio_engine.init(aerr)) {
        std::cerr << "[OpenTS4 Audio] Disabled: " << aerr << '\n';
    }

    // Zero-CLI discovery of installed TS4 app, DLC packs, and Slot_*.save files.
    DiscoveredPaths paths = discover_ts4_paths();
    const std::string app_dir = opts.app_dir.empty() ? paths.app_dir : opts.app_dir;
    const std::string packs_dir = opts.packs_dir.empty() ? paths.packs_dir : opts.packs_dir;
    std::cout << "[OpenTS4] app_dir='" << app_dir << "' saves=" << paths.saves.size() << '\n';

    // Optional localhost live server connection (only when --connect is explicitly passed).
    protocol::TcpLineClient client;
    protocol::LiveSnapshot live_snap;
    protocol::LiveSnapshot pending_snap;
    std::vector<std::string> lines;
    if (opts.connect_port > 0) {
        if (client.connect_localhost(opts.connect_port)) {
            std::cout << "[OpenTS4 Live] Connected to opents4_pyboot on 127.0.0.1:" << opts.connect_port << '\n';
        } else {
            std::cout << "[OpenTS4 Live] Waiting for opents4_pyboot on 127.0.0.1:" << opts.connect_port << "...\n";
        }
    }

    render::OrbitCamera cam;
    cam.target = {25.0f, 1.0f, 25.0f};
    cam.distance = 36.0f;
    cam.pitch = 0.58f;
    cam.yaw = 0.78f;

    GameState game_state = GameState::IntroMovie;
    HudState hud{};
    hud.screen = ViewerScreen::Loading;
    hud.loading_label = "STARTING... (CLICK OR PRESS ANY KEY TO SKIP)";
    hud.saves = paths.saves;

    // Embedded Ruffle host + ExternalInterface router for real UI.package .gfx movies.
    gfx::ExternalInterfaceRouter ei_router;
    gfx::RuffleHost ruffle_host;
    std::vector<uint8_t> ruffle_rgba;
    render::GpuTexture ruffle_tex{};
    // Known real Scaleform .gfx movie IDs inside Data/Client/UI.package.
    constexpr uint64_t kMoviePressStart   = 0xaf319b505e530632ULL;
    constexpr uint64_t kMovieSaveLoad     = 0xd370fd2a3d3587e7ULL;
    constexpr uint64_t kMovieBuildBuyNav  = 0x82c9414e81f7359fULL;
    constexpr uint64_t kMovieMotivePanel  = 0x93958a845e285baULL;
    constexpr uint64_t kMovieSimInfoTray  = 0x5ffb8ae26bc11e96ULL;
    constexpr uint64_t kMovieCameraCtrl   = 0x56f3db6f62150737ULL;
    constexpr uint64_t kMoviePieMenu      = 0xf335c695884b7e64ULL;
    constexpr uint64_t kMovieBuildBuyInv  = 0x8f73b2baf7616fb7ULL;
    constexpr uint64_t kMovieOptionsMenu  = 0xa6fa815503559544ULL;
    constexpr uint64_t kMovieEscapeMenu   = 0x8b30d6aa3044385dULL;
    const std::vector<std::pair<uint64_t, const char*>> kInLotMovies = {
        {kMovieBuildBuyNav, "buildbuynavigation"},
        {kMovieMotivePanel, "siminfomotivepanel"},
        {kMovieSimInfoTray, "siminfotray"},
        {kMovieCameraCtrl,  "cameracontrol"},
        {kMoviePieMenu,     "piemenu"},
        {kMovieBuildBuyInv, "buildbuyinventory"},
        {kMovieOptionsMenu, "optionsmenu"},
    };
    size_t inlot_movie_idx = 0;

    bool ruffle_tried_menu = false;
    bool ruffle_logged_active = false;
    bool ruffle_logged_stats = false;
    uint64_t current_ui_movie = 0;
    std::vector<gfx::CompactedFontEntry> shared_fonts;
    std::vector<render::UiSpriteDraw> ruffle_sprites;
    if (ruffle_host.available()) {
        ei_router.register_command("ui.dialog.respond", [](const std::string& args) {
            std::cout << "[Ruffle EI] ui.dialog.respond(" << args << ")\n";
        });
        ei_router.register_command("ui.dialog.pick_result", [](const std::string& args) {
            std::cout << "[Ruffle EI] ui.dialog.pick_result(" << args << ")\n";
        });
        ei_router.register_command("CallGameService", [](const std::string& args) {
            std::cout << "[Ruffle EI] CallGameService(" << args << ")\n";
        });
        if (ruffle_host.init(1024, 768, &ei_router)) {
            std::cout << "[OpenTS4 Ruffle] Headless wgpu/Metal host initialized (1024x768)\n";
        } else {
            std::cerr << "[OpenTS4 Ruffle] Failed to init headless wgpu host (using fallback HUD)\n";
        }
    }

    auto try_load_ui_movie = [&](uint64_t instance_id, const char* label) -> bool {
        if (!ruffle_host.available() || app_dir.empty()) return false;
        assets::DbpfPackage uipkg;
        std::string uerr;
        if (!uipkg.open(app_dir + "/Data/Client/UI.package", uerr)) return false;

        // Resolve DefineExternalImage2 DDS atlases directly from UI.package.
        // EA UI.package stores split YCoCg+Alpha in a pair of ATI2N DDS textures:
        //   full-res (W x H):     ch0 = A,  ch1 = Y
        //   half-res (W/2 x H/2): ch0 = Co, ch1 = Cg
        gfx::DdsAtlasResolver dds_resolver = [&](const std::string& filename, uint16_t ew, uint16_t eh,
                                                 std::vector<uint8_t>& rgba_out, uint32_t& out_w, uint32_t& out_h) -> bool {
            std::string stem = filename;
            if (auto dot = stem.rfind('.'); dot != std::string::npos) stem.resize(dot);
            const uint64_t h = core::fnv64(stem);
            std::vector<uint8_t> ya_rgba, cc_rgba;
            uint32_t yw = 0, yh = 0, cw = 0, ch = 0;
            bool is_ati2 = false;
            for (const auto& de : uipkg.entries()) {
                if (de.key.type != 0x00B2D882u || de.key.instance != h) continue;
                std::vector<uint8_t> draw, tmp;
                assets::DdsHeader dh;
                std::string derr;
                if (!uipkg.read_entry(de, draw, derr) ||
                    !assets::decode_dds_rgba(draw, dh, tmp, derr)) {
                    continue;
                }
                if (dh.fourcc == "ATI2") is_ati2 = true;
                if ((ew == 0 || eh == 0) || (dh.width == ew && dh.height == eh)) {
                    ya_rgba = std::move(tmp);
                    yw = dh.width;
                    yh = dh.height;
                } else if (dh.width == ew / 2 && dh.height == eh / 2) {
                    cc_rgba = std::move(tmp);
                    cw = dh.width;
                    ch = dh.height;
                }
            }
            if (ya_rgba.empty()) return false;
            if (is_ati2 && !cc_rgba.empty() && cw > 0 && ch > 0) {
                rgba_out.resize(static_cast<size_t>(yw) * yh * 4u);
                for (uint32_t y = 0; y < yh; ++y) {
                    const uint32_t cy = std::min(y / 2, ch - 1);
                    for (uint32_t x = 0; x < yw; ++x) {
                        const uint32_t cx = std::min(x / 2, cw - 1);
                        const size_t yi = (static_cast<size_t>(y) * yw + x) * 4u;
                        const size_t ci = (static_cast<size_t>(cy) * cw + cx) * 4u;
                        const float A  = ya_rgba[yi + 0] / 255.0f;
                        const float Y  = ya_rgba[yi + 1] / 255.0f;
                        const float Co = cc_rgba[ci + 0] / 255.0f - 0.5f;
                        const float Cg = cc_rgba[ci + 1] / 255.0f - 0.5f;
                        rgba_out[yi + 0] = static_cast<uint8_t>(std::clamp((Y + Co - Cg) * 255.0f, 0.0f, 255.0f));
                        rgba_out[yi + 1] = static_cast<uint8_t>(std::clamp((Y + Cg)      * 255.0f, 0.0f, 255.0f));
                        rgba_out[yi + 2] = static_cast<uint8_t>(std::clamp((Y - Co - Cg) * 255.0f, 0.0f, 255.0f));
                        rgba_out[yi + 3] = static_cast<uint8_t>(std::clamp(A * 255.0f, 0.0f, 255.0f));
                    }
                }
            } else {
                rgba_out = std::move(ya_rgba);
            }
            out_w = yw;
            out_h = yh;
            return true;
        };

        for (const auto& e : uipkg.entries()) {
            if (e.key.type != gfx::kResourceTypeGfxMovie || e.key.instance != instance_id) continue;
            std::vector<uint8_t> graw, swf;
            gfx::GfxShimStats stats{};
            if (!uipkg.read_entry(e, graw, uerr) ||
                !gfx::rewrite_gfx_to_swf(graw, swf, stats, uerr, dds_resolver, true, &shared_fonts)) {
                std::cerr << "[OpenTS4 Ruffle] Failed to shim " << label << ": " << uerr << '\n';
                return false;
            }
            if (ruffle_host.load_swf(swf)) {
                current_ui_movie = instance_id;
                ruffle_logged_stats = false;
                ruffle_logged_active = false;
                std::cout << "[OpenTS4 Ruffle] Loaded real UI.package movie '" << label
                          << "' (" << swf.size() << " B FWS, stripped=" << stats.exporter_info_stripped
                          << ", bg_stripped=" << stats.background_stripped
                          << ", imports_stripped=" << stats.imports_stripped
                          << ", fonts=" << stats.compacted_fonts_rewritten
                          << ", ext=" << stats.external_images_resolved << "/" << stats.external_images_seen
                          << ", sub_tag36=" << stats.sub_images_emitted << "/" << stats.sub_images_seen << ")\n";
                return true;
            }
            std::cerr << "[OpenTS4 Ruffle] ruffle_host.load_swf failed for '" << label << "'\n";
            return false;
        }
        return false;
    };

    // Background task handles for non-blocking LoadingInitial and LoadingLot states.
    std::future<std::string> mount_future;
    bool mount_started = false;
    bool archives_ready = false;

    std::future<LoadedSaveLot> lot_future;
    std::string pending_save_path;
    uint64_t pending_zone_id = 0;

    // Current loaded LDNB v3 lot architecture meshes (walls & floors).
    assets::LotArchitecture lot_arch;
    bool has_lot_arch = false;
    int32_t arch_built_level = -999;
    render::GpuMesh arch_wall_mesh{};
    render::GpuMesh arch_floor_mesh{};

    bool running = true;
    bool dragging = false;
    bool framed_lot = false;
    uint64_t last_ticks = SDL_GetTicks();
    uint64_t last_reconnect = 0;
    uint64_t last_title_ms = 0;

    std::vector<render::GpuDrawCall> draws;
    draws.reserve(1024);

    const float load_bg[3] = {0.13f, 0.22f, 0.36f};
    const float sky_rgb[3] = {0.48f, 0.68f, 0.90f};
    const float sun_dir[3] = {0.50f, 0.82f, 0.28f};

    auto show_toast = [&](const std::string& msg, uint64_t now_ms) {
        hud.status_toast = msg;
        hud.toast_until_ms = now_ms + 2800;
    };

    auto set_speed = [&](int sp) {
        hud.clock_speed = std::clamp(sp, 0, 3);
        if (opts.connect_port > 0) {
            client.send_line("SPEED\t" + std::to_string(hud.clock_speed));
        }
        audio_engine.play_speed_chime(hud.clock_speed);
    };

    auto begin_initial_load = [&]() {
        game_state = GameState::LoadingInitial;
        hud.screen = ViewerScreen::Loading;
        hud.loading_label = app_dir.empty()
            ? "NO TS4 INSTALL FOUND (SET OPENTS4_APP_DIR)"
            : "MOUNTING DBPF & UI.PACKAGE ARCHIVES...";
        if (!mount_started && !app_dir.empty()) {
            mount_started = true;
            mount_future = std::async(std::launch::async, [&cache, app_dir, packs_dir]() -> std::string {
                std::string merr;
                return cache.mount_archives(app_dir, packs_dir, merr) ? std::string{} : merr;
            });
        } else if (app_dir.empty()) {
            archives_ready = true;
        }
    };

    auto begin_lot_load = [&](const std::string& save_path, uint64_t zone_id) {
        if (save_path.empty()) return;
        pending_save_path = save_path;
        pending_zone_id = zone_id;
        game_state = GameState::LoadingLot;
        hud.screen = ViewerScreen::Loading;
        hud.show_pause_menu = false;
        hud.show_options = false;
        hud.loading_label = "LOADING LOT " + std::filesystem::path(save_path).filename().string() + "...";
        lot_future = std::async(std::launch::async, [save_path, zone_id]() {
            return load_lot_from_save(save_path, zone_id);
        });
    };

    auto upload_arch_meshes = [&](int32_t max_level) {
        assets::ArchitectureMesh wmesh, fmesh;
        assets::build_architecture_mesh(lot_arch, max_level, wmesh, fmesh);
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
        arch_built_level = max_level;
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
        if (id == "skip_load") {
            if (game_state == GameState::IntroMovie) {
                begin_initial_load();
            } else if (game_state == GameState::LoadingInitial && archives_ready) {
                game_state = GameState::MainMenu;
                hud.screen = ViewerScreen::MainMenu;
            }
        } else if (id == "resume") {
            if (has_lot_arch || !live_snap.lot_objects.empty()) {
                game_state = GameState::InLot;
                hud.screen = ViewerScreen::Live;
                inlot_movie_idx = 0;
                (void)try_load_ui_movie(kMovieBuildBuyNav, "buildbuynavigation");
                hud.show_pause_menu = false;
                hud.show_options = false;
            } else if (!hud.saves.empty()) {
                begin_lot_load(hud.saves[hud.selected_save_idx].path, live_snap.zone_id);
            }
        } else if (id == "build_buy") {
            if (has_lot_arch || !live_snap.lot_objects.empty()) {
                game_state = GameState::InLot;
                hud.screen = ViewerScreen::BuildBuy;
            } else if (!hud.saves.empty()) {
                begin_lot_load(hud.saves[hud.selected_save_idx].path, live_snap.zone_id);
            }
        } else if (id.rfind("load_save_", 0) == 0) {
            const size_t si = static_cast<size_t>(std::strtoul(id.c_str() + 10, nullptr, 10));
            if (si < hud.saves.size()) {
                hud.selected_save_idx = si;
                begin_lot_load(hud.saves[si].path, 0);
            }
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
            game_state = GameState::MainMenu;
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
                if (opts.connect_port > 0) {
                    client.send_line("SELECT_SIM\t" + std::to_string(live_snap.active_sims[si].id));
                }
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
                if (ruffle_host.active()) {
                    ruffle_host.send_key(0, static_cast<uint32_t>(k));
                }
                if (game_state == GameState::IntroMovie) {
                    begin_initial_load();
                    continue;
                }
                // Enter/Space on pressstart.gfx advances into the real Save/Load Menu .gfx.
                if (game_state == GameState::MainMenu && current_ui_movie == kMoviePressStart &&
                    (k == SDLK_RETURN || k == SDLK_SPACE)) {
                    if (try_load_ui_movie(kMovieSaveLoad, "saveloadmenu") && !hud.saves.empty()) {
                        std::cout << "[OpenTS4] Discovered saves (press Enter/L to load #1, or 1-"
                                  << std::min<size_t>(hud.saves.size(), 9) << "):\n";
                        for (size_t i = 0; i < hud.saves.size() && i < 9; ++i) {
                            std::cout << "  [" << (i + 1) << "] " << hud.saves[i].label << '\n';
                        }
                    }
                    continue;
                }
                // Enter/L (or 1..9) on saveloadmenu.gfx launches the selected save into InLot + hudlibrary.gfx.
                if (game_state == GameState::MainMenu && current_ui_movie == kMovieSaveLoad && !hud.saves.empty()) {
                    if (k == SDLK_RETURN || k == SDLK_L) {
                        begin_lot_load(hud.saves[hud.selected_save_idx].path, 0);
                        continue;
                    }
                    if (k >= SDLK_1 && k <= SDLK_9) {
                        const size_t si = static_cast<size_t>(k - SDLK_1);
                        if (si < hud.saves.size()) {
                            hud.selected_save_idx = si;
                            begin_lot_load(hud.saves[si].path, 0);
                            continue;
                        }
                    }
                }
                if (k == SDLK_ESCAPE) {
                    if (game_state == GameState::InLot) {
                        if (current_ui_movie == kMovieEscapeMenu) {
                            const auto& mv = kInLotMovies[inlot_movie_idx];
                            (void)try_load_ui_movie(mv.first, mv.second);
                        } else {
                            (void)try_load_ui_movie(kMovieEscapeMenu, "escapemenu");
                        }
                    } else {
                        running = false;
                    }
                } else if (k == SDLK_TAB && game_state == GameState::InLot) {
                    inlot_movie_idx = (inlot_movie_idx + 1) % kInLotMovies.size();
                    const auto& mv = kInLotMovies[inlot_movie_idx];
                    (void)try_load_ui_movie(mv.first, mv.second);
                } else if (k == SDLK_Q && game_state == GameState::MainMenu) {
                    running = false;
                } else if (k == SDLK_O) {
                    hud.show_options = !hud.show_options;
                    hud.show_pause_menu = false;
                } else if (k == SDLK_TAB && !live_snap.active_sims.empty()) {
                    hud.selected_sim_idx = (hud.selected_sim_idx + 1) % live_snap.active_sims.size();
                    if (opts.connect_port > 0) {
                        client.send_line("SELECT_SIM\t" + std::to_string(live_snap.active_sims[hud.selected_sim_idx].id));
                    }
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
            } else if (ev.type == SDL_EVENT_KEY_UP) {
                if (ruffle_host.active()) {
                    ruffle_host.send_key(1, static_cast<uint32_t>(ev.key.key));
                }
            } else if (ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN && ev.button.button == SDL_BUTTON_RIGHT) {
                if (game_state == GameState::InLot && hud.screen == ViewerScreen::Live && !live_snap.active_sims.empty() && opts.connect_port > 0) {
                    const auto& sel = live_snap.active_sims[hud.selected_sim_idx];
                    std::ostringstream cmd;
                    cmd << "MOVE_TO\t" << sel.id << '\t' << cam.target.x << '\t' << cam.target.z;
                    client.send_line(cmd.str());
                    show_toast("MOVE TO: " + sel.first_name, now);
                    audio_engine.play_ui_click();
                }
            } else if (ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN && ev.button.button == SDL_BUTTON_LEFT) {
                if (ruffle_host.active()) {
                    ruffle_host.send_mouse(1, ev.button.x * (ruffle_host.width() / vw), ev.button.y * (ruffle_host.height() / vh), 1);
                }
                const std::string hit = hit_test_hud(hud, ev.button.x, ev.button.y);
                if (!hit.empty()) {
                    handle_button(hit, now);
                } else if (game_state == GameState::IntroMovie) {
                    begin_initial_load();
                } else if (game_state == GameState::MainMenu && current_ui_movie == kMoviePressStart) {
                    if (try_load_ui_movie(kMovieSaveLoad, "saveloadmenu") && !hud.saves.empty()) {
                        std::cout << "[OpenTS4] Discovered saves (press Enter/L to load #1, or 1-"
                                  << std::min<size_t>(hud.saves.size(), 9) << "):\n";
                        for (size_t i = 0; i < hud.saves.size() && i < 9; ++i) {
                            std::cout << "  [" << (i + 1) << "] " << hud.saves[i].label << '\n';
                        }
                    }
                } else if (!hud.show_options && !hud.show_pause_menu) {
                    dragging = true;
                }
            } else if (ev.type == SDL_EVENT_MOUSE_BUTTON_UP && ev.button.button == SDL_BUTTON_LEFT) {
                if (ruffle_host.active()) {
                    ruffle_host.send_mouse(2, ev.button.x * (ruffle_host.width() / vw), ev.button.y * (ruffle_host.height() / vh), 1);
                }
                dragging = false;
            } else if (ev.type == SDL_EVENT_MOUSE_MOTION) {
                if (ruffle_host.active()) {
                    ruffle_host.send_mouse(0, ev.motion.x * (ruffle_host.width() / vw), ev.motion.y * (ruffle_host.height() / vh), 0);
                }
                if (dragging) {
                    cam.orbit(-ev.motion.xrel * 0.007f, ev.motion.yrel * 0.007f);
                }
            } else if (ev.type == SDL_EVENT_MOUSE_WHEEL && hud.screen != ViewerScreen::Loading) {
                cam.zoom(-ev.wheel.y * 2.0f);
            }
        }

        // --- GameState transitions ---
        if (game_state == GameState::IntroMovie) {
            begin_initial_load();
        } else if (game_state == GameState::LoadingInitial) {
            if (mount_future.valid() && future_ready(mount_future)) {
                const std::string merr = mount_future.get();
                if (!merr.empty()) {
                    std::cerr << "[OpenTS4] Archive mount warning: " << merr << '\n';
                } else {
                    (void)cache.load_sim_body_geom(gpu);
                    // Load shared font movie (I=0x5c7cb2846f0fca7a) and map 8 text fonts + Sims4 Symbols.
                    assets::DbpfPackage uipkg;
                    std::string uerr;
                    if (!app_dir.empty() && uipkg.open(app_dir + "/Data/Client/UI.package", uerr)) {
                        for (const auto& e : uipkg.entries()) {
                            if (e.key.type == gfx::kResourceTypeGfxMovie &&
                                e.key.instance == gfx::kSharedFontMovieInstance) {
                                std::vector<uint8_t> fraw;
                                if (uipkg.read_entry(e, fraw, uerr) &&
                                    gfx::parse_compacted_fonts(fraw, shared_fonts, uerr)) {
                                    size_t mapped = 0;
                                    bool has_sym = false;
                                    for (const auto& fe : shared_fonts) {
                                        if (fe.is_symbol_font) has_sym = true;
                                        else if (!fe.substitute_ttf_path.empty()) ++mapped;
                                    }
                                    std::cout << "[OpenTS4 UI] Shared fonts: " << shared_fonts.size()
                                              << " parsed (" << mapped << " TTF substitutes, symbols="
                                              << (has_sym ? "DefineFont3" : "missing") << ")\n";
                                }
                                break;
                            }
                        }
                    }
                }
                archives_ready = true;
            }
            if (archives_ready) {
                if (!ruffle_tried_menu) {
                    ruffle_tried_menu = true;
                    // Real pressstart.gfx (I=0xaf319b505e530632) from Data/Client/UI.package.
                    (void)try_load_ui_movie(kMoviePressStart, "pressstart");
                }
                if (!opts.save_path.empty()) {
                    begin_lot_load(opts.save_path, live_snap.zone_id);
                } else {
                    game_state = GameState::MainMenu;
                    hud.screen = ViewerScreen::MainMenu;
                }
            }
        } else if (game_state == GameState::LoadingLot && lot_future.valid() && future_ready(lot_future)) {
            LoadedSaveLot loaded = lot_future.get();
            if (loaded.ok) {
                lot_arch = std::move(loaded.architecture);
                has_lot_arch = !lot_arch.floors.empty() || !lot_arch.walls.empty();
                upload_arch_meshes(hud.max_floor_level);
                if (opts.connect_port <= 0 || live_snap.lot_objects.empty()) {
                    live_snap.lot_objects = std::move(loaded.objects);
                    live_snap.zone_id = loaded.zone_id;
                    if (live_snap.household_name.empty()) {
                        live_snap.household_name = std::filesystem::path(pending_save_path).stem().string();
                    }
                }
                cam.target = {loaded.center_x, 1.0f, loaded.center_z};
                cam.distance = 36.0f;
                framed_lot = true;
                std::cout << "[OpenTS4 LDNB] Loaded zone=0x" << std::hex << loaded.zone_id << std::dec
                          << " " << static_cast<int>(loaded.width) << "x"
                          << static_cast<int>(loaded.depth) << "x" << static_cast<int>(loaded.num_levels)
                          << " floors=" << lot_arch.floors.size() << " (" << loaded.floor_tris << " tris)"
                          << " walls=" << lot_arch.walls.size() << " (" << loaded.wall_tris << " tris)"
                          << " objects=" << live_snap.lot_objects.size()
                          << " obj_bounds=[" << loaded.obj_min_x << ".." << loaded.obj_max_x
                          << ", " << loaded.obj_min_z << ".." << loaded.obj_max_z << "]"
                          << " elev_ok=" << loaded.elev_valid
                          << " elev_nan=" << loaded.elev_nan << '\n';
                game_state = GameState::InLot;
                hud.screen = ViewerScreen::Live;
                inlot_movie_idx = 0;
                (void)try_load_ui_movie(kMovieBuildBuyNav, "buildbuynavigation");
            } else {
                show_toast("LOAD FAILED: " + loaded.error, now);
                game_state = GameState::MainMenu;
                hud.screen = ViewerScreen::MainMenu;
            }
        }

        // Optional live snapshot stream from opents4_pyboot (--connect).
        if (opts.connect_port > 0) {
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
            if (!framed_lot && !live_snap.lot_objects.empty() && game_state == GameState::InLot) {
                float sx = 0.0f, sy = 0.0f, sz = 0.0f;
                for (const auto& obj : live_snap.lot_objects) { sx += obj.x; sy += obj.y; sz += obj.z; }
                const float inv = 1.0f / static_cast<float>(live_snap.lot_objects.size());
                cam.target = {sx * inv, std::max(0.5f, sy * inv), sz * inv};
                framed_lot = true;
            }
        }

        if (game_state == GameState::InLot) {
            const bool* keys = SDL_GetKeyboardState(nullptr);
            const float pan_speed = 18.0f * dt * std::max(0.5f, cam.distance / 28.0f);
            const float sin_y = std::sin(cam.yaw);
            const float cos_y = std::cos(cam.yaw);
            if (keys[SDL_SCANCODE_W] || keys[SDL_SCANCODE_UP])    { cam.target.x -= sin_y * pan_speed; cam.target.z -= cos_y * pan_speed; }
            if (keys[SDL_SCANCODE_S] || keys[SDL_SCANCODE_DOWN])  { cam.target.x += sin_y * pan_speed; cam.target.z += cos_y * pan_speed; }
            if (keys[SDL_SCANCODE_A] || keys[SDL_SCANCODE_LEFT])  { cam.target.x -= cos_y * pan_speed; cam.target.z += sin_y * pan_speed; }
            if (keys[SDL_SCANCODE_D] || keys[SDL_SCANCODE_RIGHT]) { cam.target.x += cos_y * pan_speed; cam.target.z -= sin_y * pan_speed; }
        }

        // --- Render Frame ---
        draws.clear();
        const bool is_loading = (hud.screen == ViewerScreen::Loading);
        const float* bg = is_loading ? load_bg : sky_rgb;
        render::OrbitCamera active_cam = cam;

        if (is_loading && !ruffle_host.active()) {
            // Only clear background before Ruffle loads its first real .gfx movie (no 3D plumbob splash).
        } else {
            if (game_state == GameState::MainMenu && !dragging) {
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
            if (has_lot_arch) {
                if (arch_built_level != hud.max_floor_level) {
                    upload_arch_meshes(hud.max_floor_level);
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
                    if (part->texture) { sdc.tint[0] = 1.0f; sdc.tint[1] = 1.0f; sdc.tint[2] = 1.0f; }
                    else if (is_sel)   { sdc.tint[0] = 0.95f; sdc.tint[1] = 0.72f; sdc.tint[2] = 0.86f; }
                    else               { sdc.tint[0] = 0.84f; sdc.tint[1] = 0.74f; sdc.tint[2] = 0.66f; }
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
                        sdc.model[0] *= 0.45f; sdc.model[5] *= 1.70f; sdc.model[10] *= 0.32f;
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
                pdc.tint[0] = is_sel ? 0.22f : 0.32f;
                pdc.tint[1] = is_sel ? 0.96f : 0.72f;
                pdc.tint[2] = is_sel ? 0.34f : 0.46f;
                pdc.tint[3] = 1.0f;
                draws.push_back(pdc);
            }
        }

        // Always composite real Ruffle RGBA framebuffer over Metal viewport (no native shim UI fallback).
        ruffle_sprites.clear();
        if (ruffle_host.active()) {
            ruffle_host.tick(static_cast<double>(dt) * 1000.0);
            if (ruffle_host.render_rgba(ruffle_rgba) && ruffle_rgba.size() >= 4) {
                if (!ruffle_logged_stats) {
                    const size_t n_px = ruffle_rgba.size() / 4u;
                    size_t non_trans = 0, non_white = 0;
                    for (size_t i = 0; i < n_px; ++i) {
                        const uint8_t* p = ruffle_rgba.data() + i * 4u;
                        if (p[3] > 0) ++non_trans;
                        if (!(p[0] == 255 && p[1] == 255 && p[2] == 255)) ++non_white;
                    }
                    if (non_trans > 0) {
                        ruffle_logged_stats = true;
                        std::cout << "[OpenTS4 Ruffle] frame stats: non_transparent="
                                  << (100.0 * non_trans / n_px) << "% non_white="
                                  << (100.0 * non_white / n_px) << "%\n";
                    }
                }
                gpu.destroy_texture(ruffle_tex);
                std::string terr;
                if (gpu.upload_rgba_texture(
                        ruffle_host.width(), ruffle_host.height(),
                        ruffle_rgba.data(), false, ruffle_tex, terr)) {
                    render::UiSpriteDraw sp{};
                    sp.texture = &ruffle_tex;
                    sp.x = 0.0f; sp.y = 0.0f; sp.w = vw; sp.h = vh;
                    sp.u0 = 0.0f; sp.v0 = 0.0f; sp.u1 = 1.0f; sp.v1 = 1.0f;
                    sp.tint[0] = 1.0f; sp.tint[1] = 1.0f; sp.tint[2] = 1.0f; sp.tint[3] = 1.0f;
                    ruffle_sprites.push_back(sp);
                    if (!ruffle_logged_active) {
                        ruffle_logged_active = true;
                        std::cout << "[OpenTS4 UI] Compositing real Ruffle RGBA over Metal ("
                                  << ruffle_host.width() << "x" << ruffle_host.height() << ")\n";
                    }
                }
            }
        }

        gpu.render_frame(active_cam, draws, bg, sun_dir, 0.1f, 600.0f, nullptr, ruffle_sprites);

        if (now - last_title_ms > 400) {
            last_title_ms = now;
            const std::string title =
                "The Sims 4" + (live_snap.household_name.empty() ? "" : (" — " + live_snap.household_name))
                + " (" + std::to_string(cache.resolved_count()) + " models, "
                + std::to_string(cache.texture_count()) + " textures)";
            SDL_SetWindowTitle(window, title.c_str());
        }
    }

    audio_engine.shutdown();
    gpu.destroy_texture(ruffle_tex);
    ruffle_host.shutdown();
    gpu.destroy_mesh(arch_wall_mesh);
    gpu.destroy_mesh(arch_floor_mesh);
    cache.shutdown(gpu);
    gpu.shutdown();
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}

} // namespace opents4::viewer
