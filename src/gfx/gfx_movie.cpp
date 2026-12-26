// src/gfx/gfx_movie.cpp
//
// Implementation of the clean-room Scaleform GFx v15 tag parser.

#include "gfx/gfx_movie.hpp"

#include <cstring>

namespace opents4::gfx {

namespace {

constexpr uint16_t kTagEnd                 = 0;
constexpr uint16_t kTagDefineShape         = 2;
constexpr uint16_t kTagSetBackgroundColor  = 9;
constexpr uint16_t kTagDefineShape2        = 22;
constexpr uint16_t kTagPlaceObject2        = 26;
constexpr uint16_t kTagDefineShape3        = 32;
constexpr uint16_t kTagDefineEditText      = 37;
constexpr uint16_t kTagDefineSprite        = 39;
constexpr uint16_t kTagPlaceObject3        = 70;
constexpr uint16_t kTagSymbolClass         = 76;
constexpr uint16_t kTagDoAbc2              = 82;
constexpr uint16_t kTagDefineShape4        = 83;
constexpr uint16_t kTagDefineSubImage      = 1008;
constexpr uint16_t kTagDefineExternalImg2  = 1009;

} // namespace

bool parse_gfx_movie(
    std::span<const uint8_t> data,
    GfxMovie& out,
    std::string& error
) {
    out = {};
    if (data.size() < 16) {
        error = "GFX payload too small";
        return false;
    }
    out.magic.assign(reinterpret_cast<const char*>(data.data()), 3);
    if (out.magic != "GFX" && out.magic != "FWS") {
        error = "Unsupported GFX/SWF magic: " + out.magic;
        return false;
    }

    out.version = data[3];
    SwfReader r(data);
    (void)r.skip(4);
    if (!r.read_u32(out.file_length) || !r.read_rect(out.stage_rect)) {
        error = "Failed reading GFX header/stage rect";
        return false;
    }
    uint16_t fr_fixed = 0;
    if (!r.read_u16(fr_fixed) || !r.read_u16(out.frame_count)) {
        error = "Failed reading GFX frame rate/count";
        return false;
    }
    out.frame_rate = static_cast<float>(fr_fixed) / 256.0f;

    SwfTagHeader th{};
    while (r.remaining() >= 2 && r.read_tag_header(th)) {
        const size_t body_start = r.tell();
        const size_t body_end = body_start + th.length;
        SwfReader tr(data.subspan(body_start, th.length));
        ++out.tag_count;

        switch (th.tag_id) {
            case kTagSetBackgroundColor:
                (void)tr.read_u8(out.bg_r);
                (void)tr.read_u8(out.bg_g);
                (void)tr.read_u8(out.bg_b);
                break;

            case kTagDefineShape:
            case kTagDefineShape2:
            case kTagDefineShape3:
            case kTagDefineShape4:
                ++out.shape_count;
                break;

            case kTagDefineSprite:
                ++out.sprite_count;
                break;

            case kTagDefineEditText:
                ++out.text_count;
                break;

            case kTagPlaceObject2:
            case kTagPlaceObject3:
                ++out.place_count;
                break;

            case kTagSymbolClass: {
                uint16_t count = 0;
                if (tr.read_u16(count)) {
                    for (uint16_t i = 0; i < count; ++i) {
                        GfxSymbol sym{};
                        if (!tr.read_u16(sym.character_id) || !tr.read_cstr(sym.class_name)) break;
                        out.symbols.push_back(std::move(sym));
                    }
                }
                break;
            }

            case kTagDoAbc2: {
                GfxAbcBlock abc{};
                if (tr.read_u32(abc.flags) && tr.read_cstr(abc.name)) {
                    abc.bytecode_offset = body_start + tr.tell();
                    abc.bytecode_length = tr.remaining();
                    out.abc_blocks.push_back(std::move(abc));
                }
                break;
            }

            case kTagDefineExternalImg2: {
                GfxExternalImage img{};
                uint32_t img_id_u32 = 0;
                if (tr.read_u32(img_id_u32) &&
                    tr.read_u16(img.bitmap_format) &&
                    tr.read_u16(img.width) &&
                    tr.read_u16(img.height) &&
                    tr.read_pstr(img.export_name) &&
                    tr.read_pstr(img.filename)) {
                    img.character_id = static_cast<uint16_t>(img_id_u32 & 0xFFFFu);
                    out.external_images.push_back(std::move(img));
                }
                break;
            }

            case kTagDefineSubImage: {
                GfxSubImage sub{};
                if (tr.read_u16(sub.character_id) &&
                    tr.read_u16(sub.external_image_id) &&
                    tr.read_u16(sub.x1) &&
                    tr.read_u16(sub.y1) &&
                    tr.read_u16(sub.x2) &&
                    tr.read_u16(sub.y2)) {
                    out.sub_images.push_back(sub);
                }
                break;
            }

            default:
                break;
        }

        (void)r.seek(body_end);
        if (th.tag_id == kTagEnd) break;
    }

    return true;
}

} // namespace opents4::gfx
