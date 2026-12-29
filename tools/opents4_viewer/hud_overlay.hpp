// tools/opents4_viewer/hud_overlay.hpp
//
// Clean-room interactive UI overlay driving OpenTS4's full cold-boot and live
// game flow on Metal (SDL_GPU): Loading screen, Main Menu, Live Mode HUD
// (Funds, Emotion, Skewer, Clock/Speed, Needs bars, Toolbar), Build/Buy Mode,
// Game Options Modal, and Pause/Save/Exit Dialog (Milestones P5-P7).

#pragma once

#include "game_state.hpp"
#include "protocol/live_snapshot.hpp"
#include "render/ui_overlay.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace opents4::viewer {

enum class ViewerScreen {
    Loading,
    MainMenu,
    Live,
    BuildBuy,
};

struct UiButton {
    float x = 0, y = 0, w = 0, h = 0;
    std::string id;
};

struct HudState {
    ViewerScreen screen = ViewerScreen::Loading;
    bool show_options = false;
    bool show_pause_menu = false;
    bool audio_muted = false;
    bool show_ground = true;
    bool show_wire = false;
    bool cull_backfaces = false;
    int max_floor_level = 99;
    int wall_mode = 1; // 0=down, 1=cutaway, 2=full
    int clock_speed = 1;
    size_t selected_sim_idx = 0;
    std::string status_toast;
    uint64_t toast_until_ms = 0;
    std::string loading_label;
    std::vector<DiscoveredSave> saves;
    size_t selected_save_idx = 0;
    std::vector<UiButton> buttons;
};

// Build all screen-space UI quads & text for the current frame.
void build_hud_overlay(
    render::UiBatch& ui,
    HudState& state,
    const protocol::LiveSnapshot& snap,
    const std::vector<std::string>& stbl_tips,
    size_t resolved_modls,
    size_t missed_modls,
    size_t tex_count,
    uint64_t now_ms,
    float vw,
    float vh
);

// Return the clicked button ID at (mx, my) or empty string if none.
[[nodiscard]] std::string hit_test_hud(const HudState& state, float mx, float my);

} // namespace opents4::viewer
