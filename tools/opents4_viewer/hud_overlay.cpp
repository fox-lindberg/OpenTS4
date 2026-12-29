// tools/opents4_viewer/hud_overlay.cpp
//
// Implementation of the clean-room OpenTS4 Metal HUD, Main Menu, Loading,
// Build/Buy, Options, and Pause/Save/Exit overlay screens (Milestones P5-P7).

#include "hud_overlay.hpp"

#include <algorithm>
#include <cstdio>

namespace opents4::viewer {

namespace {

std::string format_funds(int64_t money) {
    if (money <= 0) return "$0";
    std::string s = std::to_string(money);
    std::string out;
    int cnt = 0;
    for (int i = static_cast<int>(s.size()) - 1; i >= 0; --i) {
        if (cnt > 0 && (cnt % 3) == 0) out.push_back(',');
        out.push_back(s[static_cast<size_t>(i)]);
        ++cnt;
    }
    std::reverse(out.begin(), out.end());
    return "$" + out;
}

void draw_btn(
    render::UiBatch& ui,
    HudState& state,
    float x, float y, float w, float h,
    const std::string& id,
    const std::string& label,
    float br, float bg, float bb, float ba = 0.92f,
    float text_scale = 2.0f
) {
    ui.rect(x, y, w, h, br, bg, bb, ba);
    ui.border(x, y, w, h, 2.0f, 0.78f, 0.86f, 0.95f, 0.75f);
    const float tw = static_cast<float>(label.size()) * 6.0f * text_scale;
    const float tx = x + std::max(6.0f, (w - tw) * 0.5f);
    const float ty = y + (h - 7.0f * text_scale) * 0.5f;
    ui.text(tx, ty, text_scale, label, 0.96f, 0.98f, 1.0f, 1.0f);
    state.buttons.push_back({x, y, w, h, id});
}

} // namespace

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
) {
    (void)resolved_modls;
    (void)missed_modls;
    (void)tex_count;
    ui.begin(vw, vh);
    state.buttons.clear();

    // --- LOADING / INTRO SCREEN (real STBL tips from Strings_ENG_US.package) ---
    if (state.screen == ViewerScreen::Loading) {
        const std::string title = "THE SIMS 4";
        ui.text((vw - title.size() * 6.0f * 5.0f) * 0.5f, 64.0f, 5.0f, title, 0.45f, 0.95f, 0.55f, 1.0f);
        if (!state.loading_label.empty()) {
            ui.text((vw - state.loading_label.size() * 6.0f * 1.7f) * 0.5f, vh - 146.0f, 1.7f, state.loading_label, 0.72f, 0.88f, 1.0f, 0.95f);
        }
        if (!stbl_tips.empty()) {
            const std::string& tip = stbl_tips[(now_ms / 3200) % stbl_tips.size()];
            ui.text((vw - tip.size() * 6.0f * 1.8f) * 0.5f, vh - 110.0f, 1.8f, tip, 0.92f, 0.96f, 1.0f, 0.96f);
        }
        draw_btn(ui, state, vw - 220.0f, vh - 68.0f, 190.0f, 42.0f, "skip_load", "SKIP", 0.16f, 0.58f, 0.30f);
        return;
    }

    // --- MAIN MENU (real household name, real funds, real version) ---
    if (state.screen == ViewerScreen::MainMenu) {
        ui.rect(0.0f, 0.0f, 360.0f, vh, 0.06f, 0.11f, 0.22f, 0.84f);
        ui.text(32.0f, 38.0f, 3.6f, "THE SIMS 4", 0.42f, 0.95f, 0.52f, 1.0f);
        const std::string hh = snap.household_name.empty() ? "" : ("THE " + snap.household_name + " HOUSEHOLD");
        if (!hh.empty()) {
            ui.text(32.0f, 118.0f, 1.9f, hh, 0.94f, 0.97f, 1.0f, 1.0f);
        }
        ui.text(32.0f, 146.0f, 2.2f, format_funds(snap.funds), 0.45f, 0.95f, 0.55f, 1.0f);

        draw_btn(ui, state, 32.0f, 200.0f, 290.0f, 52.0f, "resume", "RESUME GAME", 0.16f, 0.60f, 0.32f, 0.95f, 2.2f);
        draw_btn(ui, state, 32.0f, 268.0f, 290.0f, 44.0f, "build_buy", "BUILD / BUY", 0.14f, 0.34f, 0.58f);
        draw_btn(ui, state, 32.0f, 326.0f, 290.0f, 44.0f, "options", "GAME OPTIONS", 0.18f, 0.24f, 0.36f);
        draw_btn(ui, state, 32.0f, 384.0f, 290.0f, 44.0f, "exit", "EXIT GAME", 0.42f, 0.16f, 0.18f);

        // Discovered local Slot_*.save selector list (capped above version footer).
        if (!state.saves.empty()) {
            const float list_top = 478.0f;
            const float footer_safe_y = vh - 56.0f;
            const int fit_rows = static_cast<int>((footer_safe_y - list_top) / 42.0f);
            if (fit_rows > 0) {
                ui.text(32.0f, 452.0f, 1.7f, "SAVED GAMES", 0.72f, 0.84f, 0.96f, 0.95f);
                const size_t max_show = std::min<size_t>(state.saves.size(), static_cast<size_t>(fit_rows));
                for (size_t i = 0; i < max_show; ++i) {
                    const bool sel = (i == state.selected_save_idx);
                    draw_btn(
                        ui, state, 32.0f, list_top + static_cast<float>(i) * 42.0f, 296.0f, 36.0f,
                        "load_save_" + std::to_string(i), state.saves[i].label,
                        sel ? 0.16f : 0.12f, sel ? 0.48f : 0.20f, sel ? 0.32f : 0.32f, 0.95f, 1.35f);
                }
            }
        }

        ui.text(32.0f, vh - 36.0f, 1.6f, "VERSION 1.130.87.1220", 0.72f, 0.80f, 0.90f, 0.85f);
        return;
    }

    // --- RED PAUSE BORDER (exact feel of real TS4 when paused!) ---
    if (state.clock_speed == 0 && state.screen == ViewerScreen::Live) {
        ui.border(0.0f, 0.0f, vw, vh, 5.0f, 0.92f, 0.14f, 0.18f, 0.92f);
    }

    // --- TOP-RIGHT MODE TOOLBAR ---
    const float tb_x = vw - 500.0f;
    ui.rect(tb_x - 8.0f, 8.0f, 498.0f, 42.0f, 0.07f, 0.11f, 0.18f, 0.86f);
    draw_btn(ui, state, tb_x,          13.0f, 110.0f, 32.0f, "toggle_bb", state.screen == ViewerScreen::BuildBuy ? "LIVE MODE" : "BUILD/BUY", 0.16f, 0.44f, 0.66f, 0.95f, 1.5f);
    const std::string fl_lbl = "FL: " + (state.max_floor_level > 10 ? std::string("ALL") : std::to_string(state.max_floor_level));
    draw_btn(ui, state, tb_x + 116.0f, 13.0f, 84.0f, 32.0f, "floor_next", fl_lbl, 0.18f, 0.26f, 0.36f, 0.95f, 1.5f);
    draw_btn(ui, state, tb_x + 206.0f, 13.0f, 84.0f, 32.0f, "toggle_audio", state.audio_muted ? "MUTED" : "AUDIO", 0.18f, 0.26f, 0.36f, 0.95f, 1.5f);
    draw_btn(ui, state, tb_x + 296.0f, 13.0f, 92.0f, 32.0f, "options", "OPTIONS", 0.18f, 0.26f, 0.36f, 0.95f, 1.5f);
    draw_btn(ui, state, tb_x + 394.0f, 13.0f, 88.0f, 32.0f, "pause_menu", "MENU", 0.22f, 0.28f, 0.40f, 0.95f, 1.5f);

    if (state.screen == ViewerScreen::BuildBuy) {
        // --- P7: BUILD/BUY MODE BAR ---
        ui.rect(0.0f, 0.0f, 440.0f, 48.0f, 0.07f, 0.11f, 0.18f, 0.90f);
        ui.text(16.0f, 15.0f, 2.0f, "BUILD / BUY  |  " + snap.household_name, 0.95f, 0.98f, 1.0f, 1.0f);

        const float bb_h = 84.0f;
        ui.rect(0.0f, vh - bb_h, vw, bb_h, 0.07f, 0.10f, 0.16f, 0.92f);
        ui.text(18.0f, vh - 68.0f, 2.2f, format_funds(snap.funds), 0.45f, 0.95f, 0.55f, 1.0f);
        ui.text(18.0f, vh - 36.0f, 1.6f, "OBJECTS: " + std::to_string(snap.lot_objects.size()) + "  |  WASD PAN  |  DRAG ORBIT  |  PGUP/PGDN FLOOR", 0.80f, 0.86f, 0.94f, 0.95f);
        draw_btn(ui, state, vw - 220.0f, vh - 62.0f, 196.0f, 42.0f, "save_copy", "SAVE COPY", 0.16f, 0.58f, 0.30f, 0.95f, 1.8f);
    } else {
        // --- P5: LIVE MODE HUD ---
        const float bot_h = 96.0f;
        ui.rect(0.0f, vh - bot_h, vw, bot_h, 0.06f, 0.09f, 0.15f, 0.88f);

        // Bottom-left: Active Sim, Emotion badge & Funds.
        const std::string sim_name = snap.active_sims.empty() ? "WAITING..." :
            (snap.active_sims[state.selected_sim_idx].first_name + " " + snap.active_sims[state.selected_sim_idx].last_name);
        ui.rect(12.0f, vh - bot_h + 10.0f, 248.0f, 76.0f, 0.11f, 0.24f, 0.18f, 0.95f);
        ui.border(12.0f, vh - bot_h + 10.0f, 248.0f, 76.0f, 2.0f, 0.40f, 0.92f, 0.52f, 0.9f);
        ui.text(22.0f, vh - bot_h + 20.0f, 1.8f, sim_name, 0.98f, 0.99f, 1.0f, 1.0f);
        ui.text(22.0f, vh - bot_h + 42.0f, 1.5f, state.clock_speed == 0 ? "PAUSED" : "FINE / LIVE", 0.55f, 0.95f, 0.65f, 1.0f);
        ui.text(22.0f, vh - bot_h + 62.0f, 1.8f, format_funds(snap.funds), 0.98f, 0.90f, 0.40f, 1.0f);

        // Bottom-center: Clickable Sim skewer + clock/speed buttons.
        const float sk_x = 276.0f;
        const float sk_w = std::max(280.0f, vw - 590.0f);
        const size_t nsims = snap.active_sims.size();
        if (nsims > 0) {
            const float cw = std::min(88.0f, (sk_w - 8.0f) / static_cast<float>(nsims) - 4.0f);
            for (size_t i = 0; i < nsims; ++i) {
                const bool sel = (i == state.selected_sim_idx);
                draw_btn(ui, state, sk_x + i * (cw + 4.0f), vh - bot_h + 10.0f, cw, 34.0f,
                         "sim_" + std::to_string(i), snap.active_sims[i].first_name,
                         sel ? 0.18f : 0.14f, sel ? 0.58f : 0.20f, sel ? 0.30f : 0.30f, 0.95f, 1.3f);
            }
        }
        draw_btn(ui, state, sk_x,          vh - bot_h + 52.0f, 52.0f, 32.0f, "spd_0", "||", state.clock_speed == 0 ? 0.72f : 0.18f, state.clock_speed == 0 ? 0.18f : 0.24f, 0.28f, 0.95f, 1.6f);
        draw_btn(ui, state, sk_x + 56.0f,  vh - bot_h + 52.0f, 46.0f, 32.0f, "spd_1", "1X", state.clock_speed == 1 ? 0.18f : 0.18f, state.clock_speed == 1 ? 0.58f : 0.24f, 0.32f, 0.95f, 1.6f);
        draw_btn(ui, state, sk_x + 106.0f, vh - bot_h + 52.0f, 46.0f, 32.0f, "spd_2", "2X", state.clock_speed == 2 ? 0.18f : 0.18f, state.clock_speed == 2 ? 0.58f : 0.24f, 0.32f, 0.95f, 1.6f);
        draw_btn(ui, state, sk_x + 156.0f, vh - bot_h + 52.0f, 46.0f, 32.0f, "spd_3", "3X", state.clock_speed == 3 ? 0.18f : 0.18f, state.clock_speed == 3 ? 0.58f : 0.24f, 0.32f, 0.95f, 1.6f);
        ui.text(sk_x + 216.0f, vh - bot_h + 62.0f, 1.7f, snap.clock_label, 0.95f, 0.97f, 1.0f, 1.0f);

        // Bottom-right: Live Needs / Motives bars for active Sim.
        const float nx = vw - 296.0f;
        ui.rect(nx, vh - bot_h + 8.0f, 284.0f, 80.0f, 0.09f, 0.14f, 0.22f, 0.92f);
        const uint64_t active_id = snap.active_sims.empty() ? 0 : snap.active_sims[state.selected_sim_idx].id;
        int drawn_m = 0;
        for (const auto& mb : snap.motives) {
            if (mb.sim_id != active_id || drawn_m >= 6) continue;
            const int col = drawn_m % 2;
            const int row = drawn_m / 2;
            const float bx = nx + 10.0f + col * 136.0f;
            const float by = vh - bot_h + 18.0f + row * 22.0f;
            const float ratio = std::clamp((mb.value + 100.0f) * 0.005f, 0.0f, 1.0f);
            ui.text(bx, by, 1.15f, mb.name.substr(0, 6), 0.90f, 0.94f, 1.0f, 1.0f);
            ui.rect(bx + 46.0f, by + 1.0f, 80.0f, 10.0f, 0.18f, 0.22f, 0.28f, 1.0f);
            const float fr = (ratio < 0.30f) ? 0.92f : (ratio < 0.60f ? 0.95f : 0.28f);
            const float fg = (ratio < 0.30f) ? 0.22f : (ratio < 0.60f ? 0.72f : 0.85f);
            ui.rect(bx + 46.0f, by + 1.0f, 80.0f * ratio, 10.0f, fr, fg, 0.22f, 1.0f);
            ++drawn_m;
        }
    }

    // --- TOAST STATUS MESSAGE ---
    if (!state.status_toast.empty() && now_ms < state.toast_until_ms) {
        const float tw = std::max(260.0f, static_cast<float>(state.status_toast.size()) * 10.5f + 24.0f);
        ui.rect((vw - tw) * 0.5f, 16.0f, tw, 34.0f, 0.10f, 0.36f, 0.20f, 0.94f);
        ui.text((vw - tw) * 0.5f + 12.0f, 26.0f, 1.6f, state.status_toast, 0.96f, 1.0f, 0.96f, 1.0f);
    }

    // --- GAME OPTIONS MODAL ---
    if (state.show_options) {
        const float mx = (vw - 440.0f) * 0.5f, my = (vh - 340.0f) * 0.5f;
        ui.rect(0, 0, vw, vh, 0.0f, 0.0f, 0.0f, 0.50f);
        ui.rect(mx, my, 440.0f, 340.0f, 0.08f, 0.12f, 0.20f, 0.97f);
        ui.border(mx, my, 440.0f, 340.0f, 2.0f, 0.45f, 0.75f, 0.95f, 0.9f);
        ui.text(mx + 24.0f, my + 20.0f, 2.4f, "GAME OPTIONS", 0.95f, 0.98f, 1.0f, 1.0f);
        draw_btn(ui, state, mx + 24.0f, my + 68.0f, 392.0f, 38.0f, "toggle_audio", std::string("AUDIO: ") + (state.audio_muted ? "OFF" : "ON"), 0.16f, 0.24f, 0.36f);
        draw_btn(ui, state, mx + 24.0f, my + 116.0f, 392.0f, 38.0f, "toggle_ground", std::string("GRASS GROUND: ") + (state.show_ground ? "ON" : "OFF"), 0.16f, 0.24f, 0.36f);
        draw_btn(ui, state, mx + 24.0f, my + 164.0f, 392.0f, 38.0f, "toggle_cull", std::string("BACKFACE CULL: ") + (state.cull_backfaces ? "ON" : "OFF"), 0.16f, 0.24f, 0.36f);
        draw_btn(ui, state, mx + 24.0f, my + 212.0f, 392.0f, 38.0f, "toggle_wire", std::string("WIREFRAME: ") + (state.show_wire ? "ON" : "OFF"), 0.16f, 0.24f, 0.36f);
        draw_btn(ui, state, mx + 120.0f, my + 276.0f, 200.0f, 42.0f, "close_modal", "APPLY & CLOSE", 0.16f, 0.58f, 0.30f);
    }

    // --- PAUSE / SAVE / EXIT MODAL ---
    if (state.show_pause_menu) {
        const float mx = (vw - 360.0f) * 0.5f, my = (vh - 360.0f) * 0.5f;
        ui.rect(0, 0, vw, vh, 0.0f, 0.0f, 0.0f, 0.52f);
        ui.rect(mx, my, 360.0f, 360.0f, 0.08f, 0.12f, 0.20f, 0.97f);
        ui.border(mx, my, 360.0f, 360.0f, 2.0f, 0.45f, 0.92f, 0.55f, 0.9f);
        ui.text(mx + 128.0f, my + 22.0f, 2.4f, "MENU", 0.95f, 0.98f, 1.0f, 1.0f);
        draw_btn(ui, state, mx + 30.0f, my + 70.0f,  300.0f, 42.0f, "close_modal", "RESUME", 0.16f, 0.58f, 0.30f);
        draw_btn(ui, state, mx + 30.0f, my + 124.0f, 300.0f, 42.0f, "save_copy", "SAVE COPY", 0.16f, 0.38f, 0.62f);
        draw_btn(ui, state, mx + 30.0f, my + 178.0f, 300.0f, 42.0f, "options", "GAME OPTIONS", 0.18f, 0.24f, 0.36f);
        draw_btn(ui, state, mx + 30.0f, my + 232.0f, 300.0f, 42.0f, "to_menu", "MAIN MENU", 0.18f, 0.24f, 0.36f);
        draw_btn(ui, state, mx + 30.0f, my + 286.0f, 300.0f, 42.0f, "exit", "EXIT GAME", 0.46f, 0.16f, 0.18f);
    }
}

std::string hit_test_hud(const HudState& state, float mx, float my) {
    // Check buttons in reverse draw order so modals/top buttons take priority.
    for (int i = static_cast<int>(state.buttons.size()) - 1; i >= 0; --i) {
        const auto& b = state.buttons[static_cast<size_t>(i)];
        if (mx >= b.x && mx <= b.x + b.w && my >= b.y && my <= b.y + b.h) {
            return b.id;
        }
    }
    return {};
}

} // namespace opents4::viewer
