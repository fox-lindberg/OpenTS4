// src/gfx/gfx_swf_shim.cpp
//
// Implementation of the clean-room .gfx -> SWF (FWS) shim and ExternalInterface router.

#include "gfx/gfx_swf_shim.hpp"
#include "gfx/compacted_font.hpp"

#include <cstring>

namespace opents4::gfx {

namespace {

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

} // namespace

bool rewrite_gfx_to_swf(
    std::span<const uint8_t> gfx_bytes,
    std::vector<uint8_t>& swf_out,
    GfxShimStats& stats_out,
    std::string& error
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
    // Emit standard uncompressed SWF header ("FWS" + version + placeholder file length).
    swf_out.push_back('F');
    swf_out.push_back('W');
    swf_out.push_back('S');
    swf_out.push_back(gfx_bytes[3]);
    swf_out.insert(swf_out.end(), {0, 0, 0, 0});
    swf_out.insert(swf_out.end(), gfx_bytes.data() + pos, gfx_bytes.data() + hdr_end);
    pos = hdr_end;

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
        } else if (tag == 1008u) { // DefineSubImage
            ++stats_out.sub_images_seen;
        } else if (tag == 1009u) { // DefineExternalImage2
            ++stats_out.external_images_seen;
        } else {
            write_tag(swf_out, tag, payload);
            ++stats_out.tags_copied;
        }

        if (tag == 0) break;
        pos += len;
    }

    // Patch final uncompressed SWF file length at bytes 4..7.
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

bool ExternalInterfaceRouter::dispatch(const std::string& name, const std::string& args) const {
    if (auto it = handlers_.find(name); it != handlers_.end()) {
        if (it->second) it->second(args);
        return true;
    }
    return is_noop_hook(name);
}

} // namespace opents4::gfx
