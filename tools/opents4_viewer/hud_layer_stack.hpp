// tools/opents4_viewer/hud_layer_stack.hpp
//
// Multi-layer Ruffle HUD compositor for real The Sims 4 UI.package .gfx movies.
// Each HudLayer owns an independent headless RuffleHost, native SWF aspect ratio,
// z-order, anchor corner, Metal RGBA texture, and ~30fps dirty-upload cadence.
// Mouse input routes top-down in local SWF space, skipping transparent pixels.

#pragma once

#include "assets/dbpf.hpp"
#include "gfx/compacted_font.hpp"
#include "gfx/gfx_swf_shim.hpp"
#include "gfx/ruffle_host.hpp"
#include "render/gpu_renderer.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace opents4::viewer {

enum class HudAnchor {
    StretchFull,
    TopLeft,
    TopCenter,
    TopRight,
    BottomLeft,
    BottomRight,
    Center,
};

struct HudLayer {
    std::string name;
    uint64_t movie_id = 0;
    int z_order = 0;
    bool visible = true;
    HudAnchor anchor = HudAnchor::TopLeft;
    float native_w = 1024.0f;
    float native_h = 768.0f;
    float scale_mul = 1.0f;
    float offset_x = 0.0f;
    float offset_y = 0.0f;

    std::unique_ptr<gfx::RuffleHost> host;
    std::vector<uint8_t> rgba;
    render::GpuTexture tex{};
    double tick_accum_ms = 0.0;
    bool uploaded_once = false;
    bool logged_stats = false;

    // Tight normalized [0..1] and pixel bounding box of visible pixels (alpha > 8).
    bool has_content_bounds = false;
    uint32_t vis_min_x = 0;
    uint32_t vis_min_y = 0;
    uint32_t vis_max_x = 0;
    uint32_t vis_max_y = 0;
    float cb_x0 = 0.0f;
    float cb_y0 = 0.0f;
    float cb_x1 = 1.0f;
    float cb_y1 = 1.0f;
    float last_scale = 1.0f;
    float last_log_vw = -1.0f;
    float last_log_vh = -1.0f;
    bool logged_layout = false;

    // Computed window-space rectangle updated each frame.
    float screen_x = 0.0f;
    float screen_y = 0.0f;
    float screen_w = 0.0f;
    float screen_h = 0.0f;
};

class HudLayerStack {
public:
    HudLayerStack() = default;
    ~HudLayerStack() = default;

    HudLayerStack(const HudLayerStack&) = delete;
    HudLayerStack& operator=(const HudLayerStack&) = delete;

    // Load a real UI.package .gfx movie into a new z-ordered anchored layer.
    [[nodiscard]] bool add_layer(
        assets::DbpfPackage& uipkg,
        const std::vector<gfx::CompactedFontEntry>& shared_fonts,
        gfx::ExternalInterfaceRouter* router,
        uint64_t movie_id,
        const std::string& name,
        int z_order,
        HudAnchor anchor,
        bool visible = true,
        float scale_mul = 1.0f,
        float offset_x = 0.0f,
        float offset_y = 0.0f
    );

    // Toggle visibility of a named layer. Returns new visibility (false if missing).
    bool toggle_layer(const std::string& name);
    void set_layer_visible(const std::string& name, bool visible);
    [[nodiscard]] bool is_layer_visible(const std::string& name) const noexcept;
    [[nodiscard]] bool has_layer(const std::string& name) const noexcept;

    // Tick visible layers (~30Hz), re-upload dirty MTLTextures, and append sorted sprites.
    void tick_and_build_sprites(
        render::GpuRenderer& gpu,
        double dt_ms,
        float vw,
        float vh,
        std::vector<render::UiSpriteDraw>& out_sprites
    );

    // Route mouse event (kind: 0=move, 1=down, 2=up) top-down; returns true if consumed.
    bool route_mouse(uint32_t kind, float mx, float my, uint32_t button);

    // Route key event (kind: 0=down, 1=up) to the top-most visible active layer.
    void route_key(uint32_t kind, uint32_t key_code);

    // Push a UI message into a named layer's AS3 CommunicationManager.SendUIMessage.
    bool send_ui_message(const std::string& layer_name, const std::string& msg_name, const std::string& kv_pairs);
    bool send_ui_message_json(const std::string& layer_name, const std::string& msg_name, const std::string& json_payload);

    // Destroy all GPU textures and Ruffle instances.
    void clear(render::GpuRenderer& gpu) noexcept;

    [[nodiscard]] bool empty() const noexcept { return layers_.empty(); }

private:
    std::vector<std::unique_ptr<HudLayer>> layers_;
};

} // namespace opents4::viewer
