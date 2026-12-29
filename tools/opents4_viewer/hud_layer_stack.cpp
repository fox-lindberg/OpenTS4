// tools/opents4_viewer/hud_layer_stack.cpp
//
// Implementation of the multi-layer Ruffle HUD compositor with native SWF
// aspect-ratio scaling, split YCoCg ATI2N DDS decoding, dirty texture uploads,
// and alpha-aware top-down mouse routing.

#include "hud_layer_stack.hpp"

#include "assets/dds.hpp"
#include "core/hash.hpp"
#include "gfx/gfx_movie.hpp"

#include <algorithm>
#include <iostream>

namespace opents4::viewer {

namespace {

constexpr double kFrameIntervalMs = 1000.0 / 30.0; // Match TS4 SWF 30fps cadence
constexpr float kBaseUiWidth = 1024.0f;
constexpr float kBaseUiHeight = 768.0f;

// Resolve a DefineExternalImage2 DDS atlas from UI.package, decoding EA's split
// YCoCg+Alpha ATI2N texture pair when present (full-res: A,Y; half-res: Co,Cg).
gfx::DdsAtlasResolver make_ui_dds_resolver(assets::DbpfPackage& uipkg) {
    return [&uipkg](const std::string& filename, uint16_t ew, uint16_t eh,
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
}

void compute_content_bounds(HudLayer& layer) noexcept {
    if (layer.has_content_bounds || !layer.host || layer.rgba.empty()) return;
    const uint32_t w = layer.host->width();
    const uint32_t h = layer.host->height();
    if (w == 0 || h == 0 || layer.rgba.size() < static_cast<size_t>(w) * h * 4u) return;

    uint32_t min_x = w, min_y = h, max_x = 0, max_y = 0;
    bool found = false;
    for (uint32_t y = 0; y < h; ++y) {
        const uint8_t* row = layer.rgba.data() + static_cast<size_t>(y) * w * 4u;
        for (uint32_t x = 0; x < w; ++x) {
            if (row[x * 4u + 3u] > 8u) {
                found = true;
                if (x < min_x) min_x = x;
                if (x > max_x) max_x = x;
                if (y < min_y) min_y = y;
                if (y > max_y) max_y = y;
            }
        }
    }
    if (!found) return;
    layer.vis_min_x = min_x;
    layer.vis_min_y = min_y;
    layer.vis_max_x = max_x + 1u;
    layer.vis_max_y = max_y + 1u;
    layer.cb_x0 = static_cast<float>(min_x) / static_cast<float>(w);
    layer.cb_y0 = static_cast<float>(min_y) / static_cast<float>(h);
    layer.cb_x1 = static_cast<float>(max_x + 1u) / static_cast<float>(w);
    layer.cb_y1 = static_cast<float>(max_y + 1u) / static_cast<float>(h);
    layer.has_content_bounds = true;
    layer.logged_layout = false; // Trigger fresh layout debug log once bounds are known
}

void compute_anchored_rect(HudLayer& layer, float vw, float vh) noexcept {
    if (layer.anchor == HudAnchor::StretchFull) {
        if (layer.has_content_bounds && (layer.cb_x1 > layer.cb_x0) && (layer.cb_y1 > layer.cb_y0)) {
            // Scale so the tight visible artwork (e.g. pressstart 960x540 inside 1024x768)
            // fills the entire viewport edge-to-edge with no border bars.
            const float bw = layer.cb_x1 - layer.cb_x0;
            const float bh = layer.cb_y1 - layer.cb_y0;
            layer.screen_w = vw / bw;
            layer.screen_h = vh / bh;
            layer.screen_x = -layer.cb_x0 * layer.screen_w;
            layer.screen_y = -layer.cb_y0 * layer.screen_h;
            layer.last_scale = layer.screen_w / std::max(1.0f, layer.native_w);
        } else {
            layer.screen_x = 0.0f;
            layer.screen_y = 0.0f;
            layer.screen_w = vw;
            layer.screen_h = vh;
            layer.last_scale = vw / std::max(1.0f, layer.native_w);
        }
        return;
    }
    // Uniform scale anchored to reference 1024x768 canvas so panels preserve aspect ratio.
    const float ui_scale = std::min(vw / kBaseUiWidth, vh / kBaseUiHeight) * layer.scale_mul;
    layer.last_scale = ui_scale;
    layer.screen_w = layer.native_w * ui_scale;
    layer.screen_h = layer.native_h * ui_scale;

    // Anchor against the tight visible content rect rather than raw SWF whitespace.
    const float bx0 = layer.has_content_bounds ? layer.cb_x0 : 0.0f;
    const float by0 = layer.has_content_bounds ? layer.cb_y0 : 0.0f;
    const float bx1 = layer.has_content_bounds ? layer.cb_x1 : 1.0f;
    const float by1 = layer.has_content_bounds ? layer.cb_y1 : 1.0f;
    const float vis_w = (bx1 - bx0) * layer.screen_w;
    const float vis_h = (by1 - by0) * layer.screen_h;
    const float left_pad = bx0 * layer.screen_w;
    const float top_pad  = by0 * layer.screen_h;

    switch (layer.anchor) {
        case HudAnchor::TopLeft:
            layer.screen_x = -left_pad;
            layer.screen_y = -top_pad;
            break;
        case HudAnchor::TopCenter:
            layer.screen_x = (vw - vis_w) * 0.5f - left_pad;
            layer.screen_y = -top_pad;
            break;
        case HudAnchor::TopRight:
            layer.screen_x = (vw - vis_w) - left_pad;
            layer.screen_y = -top_pad;
            break;
        case HudAnchor::BottomLeft:
            layer.screen_x = -left_pad;
            layer.screen_y = (vh - vis_h) - top_pad;
            break;
        case HudAnchor::BottomRight:
            layer.screen_x = (vw - vis_w) - left_pad;
            layer.screen_y = (vh - vis_h) - top_pad;
            break;
        case HudAnchor::Center:
            layer.screen_x = (vw - vis_w) * 0.5f - left_pad;
            layer.screen_y = (vh - vis_h) * 0.5f - top_pad;
            break;
        case HudAnchor::StretchFull:
            break;
    }
    layer.screen_x += layer.offset_x;
    layer.screen_y += layer.offset_y;
}

} // namespace

bool HudLayerStack::add_layer(
    assets::DbpfPackage& uipkg,
    const std::vector<gfx::CompactedFontEntry>& shared_fonts,
    gfx::ExternalInterfaceRouter* router,
    uint64_t movie_id,
    const std::string& name,
    int z_order,
    HudAnchor anchor,
    bool visible,
    float scale_mul,
    float offset_x,
    float offset_y
) {
    for (const auto& e : uipkg.entries()) {
        if (e.key.type != gfx::kResourceTypeGfxMovie || e.key.instance != movie_id) continue;

        std::vector<uint8_t> graw, swf;
        std::string uerr;
        if (!uipkg.read_entry(e, graw, uerr)) return false;

        // Read native stage dimensions (twips -> pixels) directly from the GFX header.
        float nw = kBaseUiWidth, nh = kBaseUiHeight;
        gfx::GfxMovie meta;
        if (gfx::parse_gfx_movie(graw, meta, uerr)) {
            const float sw = meta.stage_rect.width_px();
            const float sh = meta.stage_rect.height_px();
            if (sw >= 16.0f && sh >= 16.0f) {
                nw = sw;
                nh = sh;
            }
        }

        gfx::GfxShimStats stats{};
        auto resolver = make_ui_dds_resolver(uipkg);
        if (!gfx::rewrite_gfx_to_swf(graw, swf, stats, uerr, resolver, true, &shared_fonts)) {
            std::cerr << "[HudStack] Failed to shim '" << name << "': " << uerr << '\n';
            return false;
        }

        // Preserve native aspect ratio inside Ruffle render target (cap at 1280px max edge).
        const float max_edge = 1280.0f;
        const float fit = (std::max(nw, nh) > max_edge) ? (max_edge / std::max(nw, nh)) : 1.0f;
        const uint32_t rw = std::max(1u, static_cast<uint32_t>(nw * fit));
        const uint32_t rh = std::max(1u, static_cast<uint32_t>(nh * fit));

        auto layer = std::make_unique<HudLayer>();
        layer->name = name;
        layer->movie_id = movie_id;
        layer->z_order = z_order;
        layer->visible = visible;
        layer->anchor = anchor;
        layer->native_w = nw;
        layer->native_h = nh;
        layer->scale_mul = scale_mul;
        layer->offset_x = offset_x;
        layer->offset_y = offset_y;
        layer->host = std::make_unique<gfx::RuffleHost>();

        if (!layer->host->init(rw, rh, router) || !layer->host->load_swf(swf)) {
            std::cerr << "[HudStack] Failed to init/load Ruffle layer '" << name << "'\n";
            return false;
        }

        std::cout << "[HudStack] Added '" << name << "' (" << rw << "x" << rh
                  << " native=" << nw << "x" << nh << " z=" << z_order
                  << " vis=" << (visible ? "1" : "0")
                  << " imports=" << stats.imports_stripped
                  << " fonts=" << stats.compacted_fonts_rewritten
                  << " tag36=" << stats.sub_images_emitted << "/" << stats.sub_images_seen << ")\n";

        layers_.push_back(std::move(layer));
        std::sort(layers_.begin(), layers_.end(),
                  [](const auto& a, const auto& b) { return a->z_order < b->z_order; });
        return true;
    }
    return false;
}

bool HudLayerStack::toggle_layer(const std::string& name) {
    for (auto& l : layers_) {
        if (l->name == name) {
            l->visible = !l->visible;
            std::cout << "[HudStack] '" << name << "' -> " << (l->visible ? "ON" : "OFF") << '\n';
            return l->visible;
        }
    }
    return false;
}

void HudLayerStack::set_layer_visible(const std::string& name, bool visible) {
    for (auto& l : layers_) {
        if (l->name == name) l->visible = visible;
    }
}

bool HudLayerStack::is_layer_visible(const std::string& name) const noexcept {
    for (const auto& l : layers_) {
        if (l->name == name) return l->visible;
    }
    return false;
}

bool HudLayerStack::has_layer(const std::string& name) const noexcept {
    for (const auto& l : layers_) {
        if (l->name == name) return true;
    }
    return false;
}

bool HudLayerStack::send_ui_message(
    const std::string& layer_name,
    const std::string& msg_name,
    const std::string& kv_pairs
) {
    for (auto& l : layers_) {
        if (l->name == layer_name && l->host && l->host->active()) {
            return l->host->send_ui_message(msg_name, kv_pairs);
        }
    }
    return false;
}

bool HudLayerStack::send_ui_message_json(
    const std::string& layer_name,
    const std::string& msg_name,
    const std::string& json_payload
) {
    for (auto& l : layers_) {
        if (l->name == layer_name && l->host && l->host->active()) {
            return l->host->send_ui_message_json(msg_name, json_payload);
        }
    }
    return false;
}

void HudLayerStack::tick_and_build_sprites(
    render::GpuRenderer& gpu,
    double dt_ms,
    float vw,
    float vh,
    std::vector<render::UiSpriteDraw>& out_sprites
) {
    for (auto& l : layers_) {
        if (!l->visible || !l->host || !l->host->active()) continue;
        compute_anchored_rect(*l, vw, vh);

        l->tick_accum_ms += dt_ms;
        const bool need_update = !l->uploaded_once || l->tick_accum_ms >= kFrameIntervalMs;
        if (need_update) {
            const double step_ms = l->uploaded_once ? l->tick_accum_ms : 33.3;
            l->tick_accum_ms = 0.0;
            l->host->tick(step_ms);
            if (l->host->render_rgba(l->rgba) && l->rgba.size() >= 4) {
                compute_content_bounds(*l);
                if (!l->logged_stats) {
                    const size_t n = l->rgba.size() / 4u;
                    size_t nt = 0;
                    for (size_t i = 0; i < n; ++i) if (l->rgba[i * 4u + 3] > 0) ++nt;
                    if (nt > 0) {
                        l->logged_stats = true;
                        std::cout << "[HudStack] '" << l->name << "' live: non_trans="
                                  << (100.0 * nt / n) << "%\n";
                    }
                }
                gpu.destroy_texture(l->tex);
                std::string terr;
                if (gpu.upload_rgba_texture(l->host->width(), l->host->height(),
                                            l->rgba.data(), false, l->tex, terr)) {
                    l->uploaded_once = true;
                }
            }
        }

        if (l->tex.tex) {
            compute_anchored_rect(*l, vw, vh);
            if (!l->logged_layout || l->last_log_vw != vw || l->last_log_vh != vh) {
                l->logged_layout = true;
                l->last_log_vw = vw;
                l->last_log_vh = vh;
                const uint32_t bw = l->host ? l->host->width() : 0u;
                const uint32_t bh = l->host ? l->host->height() : 0u;
                const float vx = l->screen_x + (l->has_content_bounds ? l->cb_x0 * l->screen_w : 0.0f);
                const float vy = l->screen_y + (l->has_content_bounds ? l->cb_y0 * l->screen_h : 0.0f);
                const float vwd = (l->has_content_bounds ? (l->cb_x1 - l->cb_x0) : 1.0f) * l->screen_w;
                const float vhd = (l->has_content_bounds ? (l->cb_y1 - l->cb_y0) : 1.0f) * l->screen_h;
                std::cout << "[HudLayout] layer=" << l->name
                          << " buf=" << bw << "x" << bh
                          << " vis=[" << l->vis_min_x << "," << l->vis_min_y
                          << ".." << l->vis_max_x << "," << l->vis_max_y << "]"
                          << " dst=[" << vx << "," << vy << "," << vwd << "," << vhd << "]"
                          << " scale=" << l->last_scale << '\n';
            }
            render::UiSpriteDraw sp{};
            sp.texture = &l->tex;
            sp.x = l->screen_x;
            sp.y = l->screen_y;
            sp.w = l->screen_w;
            sp.h = l->screen_h;
            sp.u0 = 0.0f; sp.v0 = 0.0f; sp.u1 = 1.0f; sp.v1 = 1.0f;
            sp.tint[0] = 1.0f; sp.tint[1] = 1.0f; sp.tint[2] = 1.0f; sp.tint[3] = 1.0f;
            out_sprites.push_back(sp);
        }
    }
}

bool HudLayerStack::route_mouse(uint32_t kind, float mx, float my, uint32_t button) {
    // Walk top-down by z-order.
    for (auto it = layers_.rbegin(); it != layers_.rend(); ++it) {
        auto& l = *it;
        if (!l->visible || !l->host || !l->host->active()) continue;
        if (l->screen_w <= 0.0f || l->screen_h <= 0.0f) continue;
        if (mx < l->screen_x || mx >= l->screen_x + l->screen_w ||
            my < l->screen_y || my >= l->screen_y + l->screen_h) {
            continue;
        }
        const float u = (mx - l->screen_x) / l->screen_w;
        const float v = (my - l->screen_y) / l->screen_h;
        const double lx = u * l->host->width();
        const double ly = v * l->host->height();

        // Skip fully transparent pixels on clicks so input falls through to layers or 3D lot.
        if (kind != 0 && !l->rgba.empty()) {
            const uint32_t px = std::min<uint32_t>(static_cast<uint32_t>(lx), l->host->width() - 1);
            const uint32_t py = std::min<uint32_t>(static_cast<uint32_t>(ly), l->host->height() - 1);
            const uint8_t alpha = l->rgba[(static_cast<size_t>(py) * l->host->width() + px) * 4u + 3u];
            if (alpha == 0) continue;
        }

        l->host->send_mouse(kind, lx, ly, button);
        if (kind != 0) return true; // Consume non-move events on hit opaque pixel
    }
    return false;
}

void HudLayerStack::route_key(uint32_t kind, uint32_t key_code) {
    for (auto it = layers_.rbegin(); it != layers_.rend(); ++it) {
        auto& l = *it;
        if (l->visible && l->host && l->host->active()) {
            l->host->send_key(kind, key_code);
            return;
        }
    }
}

void HudLayerStack::clear(render::GpuRenderer& gpu) noexcept {
    for (auto& l : layers_) {
        gpu.destroy_texture(l->tex);
        if (l->host) l->host->shutdown();
    }
    layers_.clear();
}

} // namespace opents4::viewer
