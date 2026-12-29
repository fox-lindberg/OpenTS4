// src/gfx/gfx_swf_shim.cpp
//
// Implementation of the clean-room .gfx -> SWF (FWS) shim and ExternalInterface router.

#include "gfx/gfx_swf_shim.hpp"
#include "gfx/abc_bootstrap.hpp"
#include "gfx/compacted_font.hpp"

#include <zlib.h>

#include <algorithm>
#include <cstring>
#include <unordered_map>

namespace opents4::gfx {

namespace {

struct CachedAtlas {
    uint32_t width = 0;
    uint32_t height = 0;
    std::vector<uint8_t> rgba;
};

inline uint16_t read_u16_le(const uint8_t* p) noexcept {
    return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8);
}

inline uint32_t read_u32_le(const uint8_t* p) noexcept {
    return static_cast<uint32_t>(p[0])
         | (static_cast<uint32_t>(p[1]) << 8)
         | (static_cast<uint32_t>(p[2]) << 16)
         | (static_cast<uint32_t>(p[3]) << 24);
}

void write_tag(std::vector<uint8_t>& out, uint16_t tag_id, std::span<const uint8_t> payload) {
    if (payload.size() < 0x3Fu) {
        const uint16_t th = static_cast<uint16_t>((tag_id << 6) | payload.size());
        out.push_back(static_cast<uint8_t>(th & 0xFFu));
        out.push_back(static_cast<uint8_t>((th >> 8) & 0xFFu));
    } else {
        const uint16_t th = static_cast<uint16_t>((tag_id << 6) | 0x3Fu);
        const uint32_t len = static_cast<uint32_t>(payload.size());
        out.push_back(static_cast<uint8_t>(th & 0xFFu));
        out.push_back(static_cast<uint8_t>((th >> 8) & 0xFFu));
        out.push_back(static_cast<uint8_t>(len & 0xFFu));
        out.push_back(static_cast<uint8_t>((len >> 8) & 0xFFu));
        out.push_back(static_cast<uint8_t>((len >> 16) & 0xFFu));
        out.push_back(static_cast<uint8_t>((len >> 24) & 0xFFu));
    }
    out.insert(out.end(), payload.begin(), payload.end());
}

// Crop an RGBA8 sub-rect and encode as SWF DefineBitsLossless2 (tag 36, format 5: ARGB premultiplied).
bool emit_define_bits_lossless2(
    std::vector<uint8_t>& swf_out,
    uint16_t character_id,
    const CachedAtlas& atlas,
    uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2
) {
    if (atlas.width == 0 || atlas.height == 0 || atlas.rgba.empty()) return false;
    const uint32_t cx1 = std::min<uint32_t>(x1, atlas.width);
    const uint32_t cy1 = std::min<uint32_t>(y1, atlas.height);
    const uint32_t cx2 = std::min<uint32_t>(x2, atlas.width);
    const uint32_t cy2 = std::min<uint32_t>(y2, atlas.height);
    if (cx2 <= cx1 || cy2 <= cy1) return false;

    const uint32_t w = cx2 - cx1;
    const uint32_t h = cy2 - cy1;
    std::vector<uint8_t> argb(static_cast<size_t>(w) * h * 4u);
    for (uint32_t y = 0; y < h; ++y) {
        for (uint32_t x = 0; x < w; ++x) {
            const size_t src = (static_cast<size_t>(cy1 + y) * atlas.width + (cx1 + x)) * 4u;
            const size_t dst = (static_cast<size_t>(y) * w + x) * 4u;
            const uint8_t r = atlas.rgba[src + 0];
            const uint8_t g = atlas.rgba[src + 1];
            const uint8_t b = atlas.rgba[src + 2];
            const uint8_t a = atlas.rgba[src + 3];
            argb[dst + 0] = a;
            argb[dst + 1] = static_cast<uint8_t>((static_cast<uint32_t>(r) * a + 127u) / 255u);
            argb[dst + 2] = static_cast<uint8_t>((static_cast<uint32_t>(g) * a + 127u) / 255u);
            argb[dst + 3] = static_cast<uint8_t>((static_cast<uint32_t>(b) * a + 127u) / 255u);
        }
    }

    uLongf zlen = compressBound(static_cast<uLong>(argb.size()));
    std::vector<uint8_t> payload;
    payload.resize(7u + zlen);
    payload[0] = static_cast<uint8_t>(character_id & 0xFFu);
    payload[1] = static_cast<uint8_t>((character_id >> 8) & 0xFFu);
    payload[2] = 5u; // BitmapFormat 5 = 32-bit ARGB
    payload[3] = static_cast<uint8_t>(w & 0xFFu);
    payload[4] = static_cast<uint8_t>((w >> 8) & 0xFFu);
    payload[5] = static_cast<uint8_t>(h & 0xFFu);
    payload[6] = static_cast<uint8_t>((h >> 8) & 0xFFu);
    if (compress2(payload.data() + 7u, &zlen, argb.data(), static_cast<uLong>(argb.size()), 1) != Z_OK) {
        return false;
    }
    payload.resize(7u + zlen);
    write_tag(swf_out, 36u, payload); // Tag 36 = DefineBitsLossless2
    return true;
}

// In Scaleform GFx, PlaceObject3 (tag 70) with hasClassName (flags2 & 0x08) may omit
// both hasCharacter (flags1 & 0x02) and move (flags1 & 0x01). Ruffle's SWF parser
// rejects that combination with "Invalid PlaceObject type". Rewrite such tags by
// dropping invalid class-name-only PlaceObject3 records inside sprites and root.
bool is_invalid_scaleform_place3(uint16_t tag_id, std::span<const uint8_t> payload) noexcept {
    if (tag_id != 70u || payload.size() < 2) return false;
    const uint8_t f1 = payload[0];
    const uint8_t f2 = payload[1];
    return (f2 & 0x08u) != 0 && (f1 & 0x03u) == 0;
}

std::vector<uint8_t> sanitize_define_sprite(std::span<const uint8_t> payload, uint32_t& stripped_out) {
    if (payload.size() < 4) {
        return std::vector<uint8_t>(payload.begin(), payload.end());
    }
    std::vector<uint8_t> out;
    out.reserve(payload.size());
    out.insert(out.end(), payload.begin(), payload.begin() + 4); // sprite_id + frame_count
    size_t pos = 4;
    while (pos + 2 <= payload.size()) {
        const uint16_t th = read_u16_le(payload.data() + pos);
        pos += 2;
        const uint16_t tag = th >> 6;
        uint32_t len = th & 0x3Fu;
        if (len == 0x3Fu) {
            if (pos + 4 > payload.size()) break;
            len = read_u32_le(payload.data() + pos);
            pos += 4;
        }
        if (pos + len > payload.size()) break;
        const auto sub = payload.subspan(pos, len);
        if (is_invalid_scaleform_place3(tag, sub)) {
            ++stripped_out;
        } else if ((tag == 26u || tag == 70u) && sub.size() > 14 &&
                   (std::search(sub.begin(), sub.end(),
                                std::string_view("mcRetailOverlay").begin(),
                                std::string_view("mcRetailOverlay").end()) != sub.end() ||
                    std::search(sub.begin(), sub.end(),
                                std::string_view("mcInfinity").begin(),
                                std::string_view("mcInfinity").end()) != sub.end() ||
                    std::search(sub.begin(), sub.end(),
                                std::string_view("mcRecoveryPanel").begin(),
                                std::string_view("mcRecoveryPanel").end()) != sub.end())) {
            // Hide design-time overlays overlapping BuildBuySimoleonWallet and SaveLoadMenu.
            ++stripped_out;
        } else {
            write_tag(out, tag, sub);
        }
        if (tag == 0) break;
        pos += len;
    }
    return out;
}

} // namespace

bool rewrite_gfx_to_swf(
    std::span<const uint8_t> gfx_bytes,
    std::vector<uint8_t>& swf_out,
    GfxShimStats& stats_out,
    std::string& error,
    const DdsAtlasResolver& resolver,
    bool strip_background,
    const std::vector<CompactedFontEntry>* shared_fonts
) {
    swf_out.clear();
    stats_out = {};

    if (gfx_bytes.size() < 16 || std::memcmp(gfx_bytes.data(), "GFX", 3) != 0) {
        error = "Input is not an uncompressed Scaleform GFX movie";
        return false;
    }

    size_t pos = 8;
    const uint8_t nbits = gfx_bytes[pos] >> 3;
    const size_t rect_bytes = (5u + static_cast<size_t>(nbits) * 4u + 7u) / 8u;
    const size_t hdr_end = pos + rect_bytes + 4u;
    if (hdr_end > gfx_bytes.size()) {
        error = "GFX header truncated";
        return false;
    }

    swf_out.reserve(gfx_bytes.size());
    swf_out.push_back('F');
    swf_out.push_back('W');
    swf_out.push_back('S');
    swf_out.push_back(gfx_bytes[3]);
    swf_out.insert(swf_out.end(), {0, 0, 0, 0});
    swf_out.insert(swf_out.end(), gfx_bytes.data() + pos, gfx_bytes.data() + hdr_end);
    pos = hdr_end;

    std::unordered_map<uint16_t, CachedAtlas> atlases;
    bool injected_shared_fonts = false;
    bool injected_olympus_bootstrap = false;

    const auto contains_ascii = [](std::span<const uint8_t> hay, std::string_view needle) {
        if (hay.size() < needle.size()) return false;
        const auto* begin = reinterpret_cast<const char*>(hay.data());
        const auto* end = begin + hay.size();
        return std::search(begin, end, needle.begin(), needle.end()) != end;
    };

    while (pos + 2 <= gfx_bytes.size()) {
        const uint16_t th = read_u16_le(gfx_bytes.data() + pos);
        pos += 2;
        const uint16_t tag = th >> 6;
        uint32_t len = th & 0x3Fu;
        if (len == 0x3Fu) {
            if (pos + 4 > gfx_bytes.size()) {
                error = "GFX long tag length truncated";
                return false;
            }
            len = read_u32_le(gfx_bytes.data() + pos);
            pos += 4;
        }
        if (pos + len > gfx_bytes.size()) {
            error = "GFX tag payload out of bounds";
            return false;
        }
        const auto payload = gfx_bytes.subspan(pos, len);

        if (tag == 1000u) { // ExporterInfo -> strip
            ++stats_out.exporter_info_stripped;
        } else if (tag == 71u) { // ImportAssets2 -> strip so Ruffle doesn't stall root timeline
            ++stats_out.imports_stripped;
            if (!injected_shared_fonts && shared_fonts && !shared_fonts->empty()) {
                injected_shared_fonts = true;
                // Remap shared font stubs to high IDs (60001+) so they never collide
                // with the movie's own bitmap/shape character IDs (1..9).
                uint16_t remapped_id = 60001u;
                for (const auto& fe : *shared_fonts) {
                    CompactedFontEntry copy = fe;
                    copy.font_id = remapped_id++;
                    const auto df3 = build_define_font3_stub(copy);
                    write_tag(swf_out, kTagDefineFont3, df3);
                    ++stats_out.compacted_fonts_rewritten;
                }
            }
        } else if (tag == 9u && strip_background) { // SetBackgroundColor -> strip for transparent stage
            ++stats_out.background_stripped;
        } else if (tag == kTagDefineCompactedFont && len >= 3) {
            CompactedFontEntry fe{};
            fe.font_id = read_u16_le(payload.data());
            size_t cur = 2;
            while (cur < len && payload[cur] != 0) {
                fe.family_name.push_back(static_cast<char>(payload[cur++]));
            }
            const auto df3 = build_define_font3_stub(fe);
            write_tag(swf_out, kTagDefineFont3, df3);
            ++stats_out.compacted_fonts_rewritten;
        } else if (tag == 1009u && len >= 12) { // DefineExternalImage2
            ++stats_out.external_images_seen;
            if (resolver) {
                // Layout: u32 id, u16 fmt, u16 w, u16 h, u8 export_len + str, u8 file_len + str.
                const uint16_t cid = static_cast<uint16_t>(read_u32_le(payload.data()) & 0xFFFFu);
                const uint16_t w = read_u16_le(payload.data() + 6);
                const uint16_t h = read_u16_le(payload.data() + 8);
                size_t cur = 10;
                const uint8_t elen = payload[cur++];
                if (cur + elen < len) {
                    cur += elen;
                    const uint8_t flen = payload[cur++];
                    if (cur + flen <= len) {
                        const std::string fname(reinterpret_cast<const char*>(payload.data() + cur), flen);
                        CachedAtlas atlas{};
                        if (resolver(fname, w, h, atlas.rgba, atlas.width, atlas.height)) {
                            atlases[cid] = std::move(atlas);
                            ++stats_out.external_images_resolved;
                        }
                    }
                }
            }
        } else if (tag == 1008u && len >= 12) { // DefineSubImage -> DefineBitsLossless2 (36)
            ++stats_out.sub_images_seen;
            const uint16_t sub_id = read_u16_le(payload.data() + 0);
            const uint16_t ext_id = read_u16_le(payload.data() + 2);
            const uint16_t x1 = read_u16_le(payload.data() + 4);
            const uint16_t y1 = read_u16_le(payload.data() + 6);
            const uint16_t x2 = read_u16_le(payload.data() + 8);
            const uint16_t y2 = read_u16_le(payload.data() + 10);
            auto it = atlases.find(ext_id);
            if (it != atlases.end() &&
                emit_define_bits_lossless2(swf_out, sub_id, it->second, x1, y1, x2, y2)) {
                ++stats_out.sub_images_emitted;
            }
        } else if (tag == 70u && is_invalid_scaleform_place3(tag, payload)) {
            ++stats_out.tags_copied; // Dropped invalid Scaleform-only PlaceObject3
        } else if (tag == 26u && payload.size() > 14 &&
                   (std::search(payload.begin(), payload.end(),
                                std::string_view("btnVenueFundsTransfer").begin(),
                                std::string_view("btnVenueFundsTransfer").end()) != payload.end() ||
                    std::search(payload.begin(), payload.end(),
                                std::string_view("mcRecoveryPanel").begin(),
                                std::string_view("mcRecoveryPanel").end()) != payload.end())) {
            // Hide the Retail funds-transfer button and Recover Save overlay in standalone mode.
            ++stats_out.tags_copied;
        } else if (tag == 39u) { // DefineSprite -> sanitize nested PlaceObject3 sub-tags
            uint32_t dummy = 0;
            const auto clean = sanitize_define_sprite(payload, dummy);
            write_tag(swf_out, tag, clean);
            ++stats_out.tags_copied;
        } else if (tag == 82u) { // DoABC2 -> guard cyclic $cinit, UNKNOWN widgets, mcControllerHighlight & fixed Vector
            const bool need_cinit = contains_ascii(payload, "UnfinishedBusinessAspirationUpdate");
            const bool need_comm = contains_ascii(payload, "CommunicationManager");
            const bool need_hl = contains_ascii(payload, "FindControllerHighlight");
            const bool need_motive = contains_ascii(payload, "RestartCommodityContainers");
            const bool need_rec = contains_ascii(payload, "RecoveryPanel");
            if (need_cinit || need_comm || need_hl || need_motive || need_rec) {
                std::vector<uint8_t> patched(payload.begin(), payload.end());
                if (need_cinit) (void)patch_gameplay_state_cinit_guard(patched);
                if (need_comm) (void)patch_comm_mgr_unknown_widget_guard(patched);
                if (need_hl) (void)patch_highlight_extension_guard(patched);
                if (need_motive) (void)patch_motive_panel_fixed_vector_guard(patched);
                if (need_rec) (void)patch_recovery_panel_guard(patched);
                write_tag(swf_out, tag, patched);
            } else {
                write_tag(swf_out, tag, payload);
            }
            ++stats_out.tags_copied;
            if (!injected_olympus_bootstrap) {
                const bool has_loc = contains_ascii(payload, "sGetLocalizedStringFunc");
                const bool has_tags = contains_ascii(payload, "sGetTagForHashFunc");
                if (has_loc || has_tags) {
                    const auto boot = build_olympus_bootstrap_doabc2(has_loc, has_tags);
                    if (!boot.empty()) {
                        write_tag(swf_out, 82u, boot);
                        injected_olympus_bootstrap = true;
                    }
                }
            }
        } else {
            write_tag(swf_out, tag, payload);
            ++stats_out.tags_copied;
        }

        if (tag == 0) break;
        pos += len;
    }

    const uint32_t flen = static_cast<uint32_t>(swf_out.size());
    std::memcpy(swf_out.data() + 4, &flen, 4);
    return true;
}

const std::vector<std::string>& ExternalInterfaceRouter::core_command_names() {
    static const std::vector<std::string> kCore = {
        "ui.dialog.respond",
        "ui.dialog.pick_result",
        "ui.dialog.pick_result_definiton_and_count", // EA typo verbatim
        "ui.dialog.text_input",
        "ui.aspirations.set_primary",
        "ui.dialog.pick_result_family_recipe",
        "ui.dialog.close_all",
        "ui.inventory.set_sort_filter",
        "ui.leave_organization",
        "ui.toggle_silence_phone",
        "ui.check_for_phone_notification",
        "ui.webbrowser.show",
    };
    return kCore;
}

bool ExternalInterfaceRouter::is_noop_hook(const std::string& name) noexcept {
    static constexpr const char* kNoops[] = {
        "ui.throw_error",
        "ui.crashgame",
        "ui.tests.run_game_state",
        "ui.tests.stop",
        "ui.qa.close_interaction_menu",
        "ui.qa.close_magalog",
        "ui.qa.close_all_modals",
        "ui.debug_social_front_page",
        "ui.toggle_pie_menu_visualizer",
        "ui.interaction.dump_ui_state",
        "ui.qa.noop",
    };
    for (const char* n : kNoops) {
        if (name == n) return true;
    }
    return false;
}

ExternalInterfaceRouter::ExternalInterfaceRouter() = default;

void ExternalInterfaceRouter::register_command(const std::string& name, Handler handler) {
    handlers_[name] = std::move(handler);
}

void ExternalInterfaceRouter::register_query(const std::string& name, QueryHandler handler) {
    queries_[name] = std::move(handler);
}

bool ExternalInterfaceRouter::dispatch(const std::string& name, const std::string& args) const {
    bool handled = false;
    (void)dispatch_value(name, args, handled);
    return handled;
}

EiValue ExternalInterfaceRouter::dispatch_value(
    const std::string& name,
    const std::string& args,
    bool& out_handled
) const {
    if (auto qit = queries_.find(name); qit != queries_.end()) {
        out_handled = true;
        return qit->second ? qit->second(args) : EiValue::undefined();
    }
    if (auto it = handlers_.find(name); it != handlers_.end()) {
        out_handled = true;
        if (it->second) it->second(args);
        return EiValue::undefined();
    }
    out_handled = is_noop_hook(name);
    return EiValue::undefined();
}

} // namespace opents4::gfx
