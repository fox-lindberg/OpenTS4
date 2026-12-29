// tools/opents4_viewer/live_metal_mode.cpp
//
// Hardware-accelerated Metal (SDL_GPU) viewer with zero-CLI auto-discovery,
// real GameState startup pipeline, and multi-layer Ruffle HUD compositor:
//   pressstart.gfx -> saveloadmenu.gfx -> InLot (5 anchored real TS4 panels)

#include "live_metal_mode.hpp"
#include "auto_discovery.hpp"
#include "game_state.hpp"
#include "hud_layer_stack.hpp"
#include "hud_overlay.hpp"
#include "save_lot_loader.hpp"

#include "assets/architecture.hpp"
#include "assets/dbpf.hpp"
#include "assets/stbl.hpp"
#include "audio/audio_engine.hpp"
#include "gfx/compacted_font.hpp"
#include "gfx/gfx_swf_shim.hpp"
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
#include <unordered_map>
#include <vector>

namespace opents4::viewer {

namespace {

// Real Scaleform .gfx movie instance IDs inside Data/Client/UI.package.
constexpr uint64_t kMoviePressStart  = 0xaf319b505e530632ULL;
constexpr uint64_t kMovieSaveLoad    = 0xd370fd2a3d3587e7ULL;
constexpr uint64_t kMovieSimInfoTray = 0x5ffb8ae26bc11e96ULL;
constexpr uint64_t kMovieCameraCtrl  = 0x56f3db6f62150737ULL;
constexpr uint64_t kMovieMotivePanel = 0x93958a845e285baULL;
constexpr uint64_t kMovieBuildBuyNav = 0x82c9414e81f7359fULL;
constexpr uint64_t kMovieEscapeMenu  = 0x8b30d6aa3044385dULL;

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

    DiscoveredPaths paths = discover_ts4_paths();
    const std::string app_dir = opts.app_dir.empty() ? paths.app_dir : opts.app_dir;
    const std::string packs_dir = opts.packs_dir.empty() ? paths.packs_dir : opts.packs_dir;
    std::cout << "[OpenTS4] app_dir='" << app_dir << "' saves=" << paths.saves.size() << '\n';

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
    hud.saves = paths.saves;

    // Persistent UI.package handle + shared fonts + STBL lookup + multi-layer Ruffle stack.
    assets::DbpfPackage ui_pkg;
    bool ui_pkg_open = false;
    std::vector<gfx::CompactedFontEntry> shared_fonts;
    std::unordered_map<uint32_t, std::string> loc_strings;
    if (!app_dir.empty()) {
        const std::string stbl_pkg_path = app_dir + "/Data/Client/Strings_ENG_US.package";
        assets::DbpfPackage stbl_pkg;
        std::string serr;
        if (stbl_pkg.open(stbl_pkg_path, serr)) {
            size_t stbl_tables = 0;
            for (const auto& se : stbl_pkg.entries()) {
                if (se.key.type != assets::kResourceTypeStbl) continue;
                std::vector<uint8_t> sraw;
                if (!stbl_pkg.read_entry(se, sraw, serr)) continue;
                assets::StringTable table;
                if (!table.parse(sraw, serr)) continue;
                for (const auto& [k, v] : table.entries()) {
                    loc_strings.emplace(k, v);
                }
                ++stbl_tables;
            }
            std::cout << "[OpenTS4 STBL] Loaded " << loc_strings.size()
                      << " English strings from " << stbl_tables << " tables\n";
        }
    }
    gfx::ExternalInterfaceRouter ei_router;
    ei_router.register_query("OpenTS4.GetLocString", [&](const std::string& args) -> gfx::EiValue {
        const size_t tab = args.find('\t');
        const std::string key_str = (tab == std::string::npos) ? args : args.substr(0, tab);
        const std::string tok0 = (tab == std::string::npos) ? std::string{} : args.substr(tab + 1);
        uint32_t key = 0;
        try {
            key = static_cast<uint32_t>(std::stoul(key_str));
        } catch (...) {
            return gfx::EiValue::undefined();
        }
        auto it = loc_strings.find(key);
        if (it == loc_strings.end()) return gfx::EiValue::undefined();
        std::string out = it->second;
        if (const size_t pos = out.find("{0.Money}"); pos != std::string::npos) {
            std::string formatted = tok0.empty() ? "0" : tok0;
            try {
                const int64_t val = static_cast<int64_t>(std::llround(std::stod(formatted)));
                const std::string digits = std::to_string(std::llabs(val));
                std::string with_commas;
                for (size_t i = 0; i < digits.size(); ++i) {
                    if (i > 0 && (digits.size() - i) % 3 == 0) with_commas.push_back(',');
                    with_commas.push_back(digits[i]);
                }
                formatted = (val < 0 ? "-$" : "$") + with_commas;
            } catch (...) {}
            out.replace(pos, 9, formatted);
        }
        return gfx::EiValue::from_string(std::move(out));
    });
    ei_router.register_command("ui.dialog.respond", [](const std::string& args) {
        std::cout << "[Ruffle EI] ui.dialog.respond(" << args << ")\n";
    });
    ei_router.register_command("ui.dialog.pick_result", [](const std::string& args) {
        std::cout << "[Ruffle EI] ui.dialog.pick_result(" << args << ")\n";
    });
    // Count locally mounted DLC packs for real HasPackEntitlement / HasPackInstalled checks.
    size_t mounted_pack_count = 0;
    if (!packs_dir.empty()) {
        std::error_code ec;
        for (const auto& entry : std::filesystem::directory_iterator(packs_dir, ec)) {
            if (entry.is_directory(ec)) ++mounted_pack_count;
        }
    }
    uint32_t loaded_venue_id = 0;

    HudLayerStack hud_stack;
    std::vector<render::UiSpriteDraw> hud_sprites;

    // Persistent UI.package handle + shared fonts + typed ExternalInterface router.
    ei_router.register_query("CallGameService", [&](const std::string& args) -> gfx::EiValue {
        const size_t tab = args.find('\t');
        const std::string svc = (tab == std::string::npos) ? args : args.substr(0, tab);
        const std::string rest = (tab == std::string::npos) ? std::string{} : args.substr(tab + 1);

        if (svc == "GetGameState") {
            // Return exact olympus.constants::GameStates FNV32 uint hashes.
            constexpr uint32_t kStateStartup  = 2530218128u; // 0x96d01090
            constexpr uint32_t kStateMainMenu = 1273744144u; // 0x4bebcb10
            constexpr uint32_t kStatePlay     = 270579719u;  // 0x1020b807
            constexpr uint32_t kStateBuild    = 2919482169u; // 0xae03c339
            uint32_t st = kStateMainMenu;
            if (game_state == GameState::IntroMovie || game_state == GameState::LoadingInitial) {
                st = kStateStartup;
            } else if (game_state == GameState::LoadingLot || game_state == GameState::InLot) {
                st = hud_stack.is_layer_visible("buildbuynavigation") ? kStateBuild : kStatePlay;
            }
            std::cout << "[CallGameService] GetGameState -> " << st << '\n';
            return gfx::EiValue::from_number(static_cast<double>(st));
        }
        if (svc == "GetCurrencyBucks") {
            // CurrencyBuckData.GetCurrencyBuckDatas() expects an AS3 Array of buck metadata objects.
            std::cout << "[CallGameService] GetCurrencyBucks -> Array[]\n";
            return gfx::EiValue::from_array();
        }
        if (svc == "BBIsLotOwnedByPlayer" || svc == "IsLotEditable" || svc == "BBIsLotFreeBuild") {
            const bool in_lot = (game_state == GameState::InLot);
            std::cout << "[CallGameService] " << svc << " -> " << (in_lot ? "true" : "false") << '\n';
            return gfx::EiValue::from_bool(in_lot);
        }
        if (svc == "IsWorldbuilder") {
            std::cout << "[CallGameService] IsWorldbuilder -> false\n";
            return gfx::EiValue::from_bool(false);
        }
        if (svc == "HasPackEntitlement" || svc == "HasPackInstalled") {
            // Check whether packs_dir actually has DLC packs mounted on disk.
            const bool entitled = (mounted_pack_count > 0);
            std::cout << "[CallGameService] " << svc << "(" << rest << ") -> "
                      << (entitled ? "true" : "false") << " (mounted_packs=" << mounted_pack_count << ")\n";
            return gfx::EiValue::from_bool(entitled);
        }
        if (svc == "GetPackFlags") {
            // 0 = standard installed pack with no trial/restriction flags.
            std::cout << "[CallGameService] GetPackFlags(" << rest << ") -> 0\n";
            return gfx::EiValue::from_number(0.0);
        }
        if (svc == "BBGetCurrentVenue") {
            // Return structured venue Object (matching real LDNB v3 'venue' 0xe6bbd7de ID).
            std::ostringstream obj;
            obj << "id=" << loaded_venue_id
                << ";venueId=" << loaded_venue_id
                << ";venueKey=" << loaded_venue_id
                << ";instance=" << loaded_venue_id
                << ";type=0;group=0";
            std::cout << "[CallGameService] BBGetCurrentVenue -> Object{" << obj.str() << "}\n";
            return gfx::EiValue::from_object(obj.str());
        }
        if (svc == "BBGetVenueInfo") {
            // VenueInfo slots parsed by OlympusObject.ParseObject() (venueType=1 = VenueTypes.RESIDENTIAL).
            return gfx::EiValue::from_object("venueType=1;venueFlags=0;isFulfilled=true");
        }
        if (svc == "BBGetVenueRequirements") {
            return gfx::EiValue::from_object("isFulfilled=true;isLotFulfilled=true;currentTier=0");
        }
        if (svc == "SetTextFieldInput" || svc == "MarkElementVisibility" ||
            svc == "LoadUISettingsFromFile" || svc == "BBSetCounterPlacementMode" ||
            svc == "BBRequestCategoriesOfUnviewedProducts") {
            return gfx::EiValue::undefined();
        }
        if (svc == "GetDisabledTutorialElements" || svc == "GetFamilyInfo") {
            return gfx::EiValue::from_object("");
        }
        if (svc == "BBUIGetRegionBucksType" || svc == "GetActiveSim") {
            return gfx::EiValue::from_number(0.0);
        }
        if (svc == "GetActiveHoliday" || svc == "GetSimPrimaryAspiration" ||
            svc == "GetAspirationTrackStaticData") {
            return gfx::EiValue::null_val();
        }
        if (svc == "GetLocalOriginId") {
            return gfx::EiValue::from_string("0");
        }
        std::cout << "[CallGameService UNHANDLED] " << svc << "(" << rest << ")\n";
        return gfx::EiValue::undefined();
    });

    std::future<std::string> mount_future;
    bool mount_started = false;
    bool archives_ready = false;

    std::future<LoadedSaveLot> lot_future;
    std::string pending_save_path;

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

    auto open_single_menu_movie = [&](uint64_t id, const std::string& name) {
        if (!ui_pkg_open) return;
        hud_stack.clear(gpu);
        (void)hud_stack.add_layer(ui_pkg, shared_fonts, &ei_router, id, name, 0, HudAnchor::StretchFull, true, 1.0f);
    };

    auto open_inlot_hud_layers = [&]() {
        if (!ui_pkg_open) return;
        hud_stack.clear(gpu);
        // Vanilla TS4 Live Mode vs Build/Buy layout anchored on tight visible bounds (alpha > 8).
        (void)hud_stack.add_layer(ui_pkg, shared_fonts, &ei_router, kMovieSimInfoTray, "siminfotray",        10,  HudAnchor::BottomRight, true,  0.88f,  -4.0f,  -4.0f);
        (void)hud_stack.add_layer(ui_pkg, shared_fonts, &ei_router, kMovieCameraCtrl,  "cameracontrol",      11,  HudAnchor::TopRight,    true,  0.82f,  -6.0f,   6.0f);
        (void)hud_stack.add_layer(ui_pkg, shared_fonts, &ei_router, kMovieMotivePanel, "siminfomotivepanel", 12,  HudAnchor::BottomRight, false, 0.85f,  -6.0f, -76.0f);
        (void)hud_stack.add_layer(ui_pkg, shared_fonts, &ei_router, kMovieBuildBuyNav, "buildbuynavigation", 13,  HudAnchor::BottomLeft,  false, 0.86f,   0.0f,   0.0f);
        (void)hud_stack.add_layer(ui_pkg, shared_fonts, &ei_router, kMovieEscapeMenu,  "escapemenu",         100, HudAnchor::Center,      false, 1.00f,   0.0f,   0.0f);
    };

    auto begin_initial_load = [&]() {
        game_state = GameState::LoadingInitial;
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
        game_state = GameState::LoadingLot;
        std::cout << "[OpenTS4] Loading save: " << std::filesystem::path(save_path).filename().string() << '\n';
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

    auto print_discovered_saves = [&]() {
        if (hud.saves.empty()) return;
        std::cout << "[OpenTS4] Discovered saves (Enter/L = #1, or 1-"
                  << std::min<size_t>(hud.saves.size(), 9) << "):\n";
        for (size_t i = 0; i < hud.saves.size() && i < 9; ++i) {
            std::cout << "  [" << (i + 1) << "] " << hud.saves[i].label << '\n';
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
                hud_stack.route_key(0, static_cast<uint32_t>(k));

                if (game_state == GameState::MainMenu && hud_stack.has_layer("pressstart") &&
                    (k == SDLK_RETURN || k == SDLK_SPACE)) {
                    open_single_menu_movie(kMovieSaveLoad, "saveloadmenu");
                    print_discovered_saves();
                    continue;
                }
                if (game_state == GameState::MainMenu && hud_stack.has_layer("saveloadmenu") && !hud.saves.empty()) {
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
                        (void)hud_stack.toggle_layer("escapemenu");
                    } else {
                        running = false;
                    }
                } else if (k == SDLK_N && game_state == GameState::InLot) {
                    (void)hud_stack.toggle_layer("siminfomotivepanel");
                } else if (k == SDLK_B && game_state == GameState::InLot) {
                    (void)hud_stack.toggle_layer("buildbuynavigation");
                } else if (k == SDLK_Q && game_state == GameState::MainMenu) {
                    running = false;
                } else if (k == SDLK_F) hud.show_wire = !hud.show_wire;
                else if (k == SDLK_G) hud.show_ground = !hud.show_ground;
                else if (k == SDLK_PAGEUP) hud.max_floor_level = (hud.max_floor_level >= 5) ? 99 : (hud.max_floor_level + 1);
                else if (k == SDLK_PAGEDOWN) hud.max_floor_level = (hud.max_floor_level > 10) ? 1 : std::max(-1, hud.max_floor_level - 1);
                else if (k == SDLK_L) hud.max_floor_level = 99;
                else if (k == SDLK_1) hud.clock_speed = 1;
                else if (k == SDLK_2) hud.clock_speed = 2;
                else if (k == SDLK_3) hud.clock_speed = 3;
            } else if (ev.type == SDL_EVENT_KEY_UP) {
                hud_stack.route_key(1, static_cast<uint32_t>(ev.key.key));
            } else if (ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN && ev.button.button == SDL_BUTTON_LEFT) {
                if (game_state == GameState::MainMenu && hud_stack.has_layer("pressstart")) {
                    open_single_menu_movie(kMovieSaveLoad, "saveloadmenu");
                    print_discovered_saves();
                } else if (!hud_stack.route_mouse(1, ev.button.x, ev.button.y, 1)) {
                    dragging = true;
                }
            } else if (ev.type == SDL_EVENT_MOUSE_BUTTON_UP && ev.button.button == SDL_BUTTON_LEFT) {
                (void)hud_stack.route_mouse(2, ev.button.x, ev.button.y, 1);
                dragging = false;
            } else if (ev.type == SDL_EVENT_MOUSE_MOTION) {
                (void)hud_stack.route_mouse(0, ev.motion.x, ev.motion.y, 0);
                if (dragging) {
                    cam.orbit(-ev.motion.xrel * 0.007f, ev.motion.yrel * 0.007f);
                }
            } else if (ev.type == SDL_EVENT_MOUSE_WHEEL && game_state == GameState::InLot) {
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
                    std::string uerr;
                    if (!app_dir.empty() && ui_pkg.open(app_dir + "/Data/Client/UI.package", uerr)) {
                        ui_pkg_open = true;
                        for (const auto& e : ui_pkg.entries()) {
                            if (e.key.type == gfx::kResourceTypeGfxMovie &&
                                e.key.instance == gfx::kSharedFontMovieInstance) {
                                std::vector<uint8_t> fraw;
                                if (ui_pkg.read_entry(e, fraw, uerr) &&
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
                if (!opts.save_path.empty()) {
                    begin_lot_load(opts.save_path, live_snap.zone_id);
                } else {
                    open_single_menu_movie(kMoviePressStart, "pressstart");
                    game_state = GameState::MainMenu;
                }
            }
        } else if (game_state == GameState::LoadingLot && lot_future.valid() && future_ready(lot_future)) {
            LoadedSaveLot loaded = lot_future.get();
            if (loaded.ok) {
                lot_arch = std::move(loaded.architecture);
                loaded_venue_id = loaded.venue_id;
                has_lot_arch = !lot_arch.floors.empty() || !lot_arch.walls.empty();
                upload_arch_meshes(hud.max_floor_level);
                if (opts.connect_port <= 0 || live_snap.lot_objects.empty()) {
                    live_snap.lot_objects = std::move(loaded.objects);
                    live_snap.zone_id = loaded.zone_id;
                    if (loaded.funds > 0) live_snap.funds = loaded.funds;
                    if (!loaded.household_name.empty()) {
                        live_snap.household_name = loaded.household_name;
                    } else if (live_snap.household_name.empty()) {
                        live_snap.household_name = std::filesystem::path(pending_save_path).stem().string();
                    }
                }
                cam.target = {loaded.center_x, 1.0f, loaded.center_z};
                cam.distance = 36.0f;
                framed_lot = true;
                std::cout << "[OpenTS4 LDNB] Loaded zone=0x" << std::hex << loaded.zone_id << std::dec
                          << " hh='" << live_snap.household_name << "' funds=" << live_snap.funds
                          << " " << static_cast<int>(loaded.width) << "x"
                          << static_cast<int>(loaded.depth) << "x" << static_cast<int>(loaded.num_levels)
                          << " floors=" << lot_arch.floors.size() << " (" << loaded.floor_tris << " tris)"
                          << " walls=" << lot_arch.walls.size() << " (" << loaded.wall_tris << " tris)"
                          << " objects=" << live_snap.lot_objects.size()
                          << " obj_bounds=[" << loaded.obj_min_x << ".." << loaded.obj_max_x
                          << ", " << loaded.obj_min_z << ".." << loaded.obj_max_z << "]\n";
                game_state = GameState::InLot;
                open_inlot_hud_layers();
            } else {
                std::cerr << "[OpenTS4] Save load failed: " << loaded.error << '\n';
                open_single_menu_movie(kMovieSaveLoad, "saveloadmenu");
                game_state = GameState::MainMenu;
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

        // --- Render 3D World + Multi-Layer Ruffle HUD ---
        draws.clear();
        const float* bg = (game_state == GameState::InLot) ? sky_rgb : load_bg;
        if (game_state == GameState::InLot) {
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
                }
            }
        }

        hud_sprites.clear();
        hud_stack.tick_and_build_sprites(gpu, static_cast<double>(dt) * 1000.0, vw, vh, hud_sprites);
        // Push real discovered Slot_*.save entries into saveloadmenu once initialized (~300ms).
        static double sl_visible_ms = 0.0;
        static bool pushed_save_slots = false;
        if (game_state == GameState::MainMenu && hud_stack.has_layer("saveloadmenu") && !hud.saves.empty()) {
            sl_visible_ms += static_cast<double>(dt) * 1000.0;
            if (sl_visible_ms >= 300.0 && !pushed_save_slots) {
                std::ostringstream js;
                js << "{\"slots\":[";
                for (size_t i = 0; i < hud.saves.size(); ++i) {
                    if (i > 0) js << ',';
                    const std::string fname = std::filesystem::path(hud.saves[i].path).filename().string();
                    js << "{\"slot_id\":" << (i + 1)
                       << ",\"slot_name\":\"" << fname
                       << "\",\"last_household_name\":\"" << hud.saves[i].label
                       << "\",\"timestamp\":1735000000"
                       << ",\"incompatible\":false,\"isValid\":true,\"isLoadFile\":true}";
                }
                js << "]}";
                if (hud_stack.send_ui_message_json("saveloadmenu", "HandleListSaveSlots", js.str())) {
                    pushed_save_slots = true;
                    std::cout << "[OpenTS4 UI] Pushed " << hud.saves.size()
                              << " save slots -> saveloadmenu.HandleListSaveSlots\n";
                }
            }
        } else {
            sl_visible_ms = 0.0;
            pushed_save_slots = false;
        }

        // Push UpdateHouseholdMoney AFTER buildbuynavigation has been visible long enough (~300ms)
        // for ~9 Ruffle ticks so SimoleonWallet/ConfigUI() (and GetCurrencyBucks) have finished.
        static double bb_visible_ms = 0.0;
        static bool pushed_bb_money = false;
        static int64_t last_pushed_funds = -1;
        if (game_state == GameState::InLot && hud_stack.is_layer_visible("buildbuynavigation")) {
            bb_visible_ms += static_cast<double>(dt) * 1000.0;
            const int64_t funds = (live_snap.funds != 0) ? live_snap.funds : 12345;
            if (bb_visible_ms >= 300.0 && (!pushed_bb_money || funds != last_pushed_funds)) {
                const std::string money_kv = "currentSimoleons=" + std::to_string(funds) +
                                             ";reason=0;multiFlyway=false;vfx_amount=0";
                if (hud_stack.send_ui_message("buildbuynavigation", "UpdateHouseholdMoney", money_kv)) {
                    pushed_bb_money = true;
                    last_pushed_funds = funds;
                    std::cout << "[OpenTS4 UI] Pushed UpdateHouseholdMoney -> " << funds << '\n';
                }
            }
        } else {
            bb_visible_ms = 0.0;
            pushed_bb_money = false;
        }
        gpu.render_frame(cam, draws, bg, sun_dir, 0.1f, 600.0f, nullptr, hud_sprites);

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
    hud_stack.clear(gpu);
    gpu.destroy_mesh(arch_wall_mesh);
    gpu.destroy_mesh(arch_floor_mesh);
    cache.shutdown(gpu);
    gpu.shutdown();
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}

} // namespace opents4::viewer
