// src/gfx/gfx_sprite_atlas.cpp
//
// Implementation of the real UI.package GFX -> DDS sprite atlas resolver.

#include "gfx/gfx_sprite_atlas.hpp"
#include "assets/gfx.hpp"
#include "gfx/gfx_movie.hpp"

#include <unordered_map>

namespace opents4::gfx {

namespace {

std::string strip_dds_ext(const std::string& fn) {
    if (fn.size() > 4) {
        const std::string tail = fn.substr(fn.size() - 4);
        if (tail == ".dds" || tail == ".DDS") {
            return fn.substr(0, fn.size() - 4);
        }
    }
    return fn;
}

} // namespace

bool GfxSpriteAtlas::build_from_ui_package(
    const assets::DbpfPackage& ui_pkg,
    std::string& error
) {
    movie_count_ = 0;
    resolved_images_ = 0;
    missed_images_ = 0;
    sprites_.clear();
    symbols_.clear();

    // Index all DDS entries in UI.package by 64-bit instance hash.
    std::unordered_map<uint64_t, core::TgiKey> dds_by_inst;
    dds_by_inst.reserve(1024);
    for (const auto& e : ui_pkg.entries()) {
        if (e.key.type == assets::kResourceTypeDds) {
            dds_by_inst.emplace(e.key.instance, e.key);
        }
    }

    for (const auto& e : ui_pkg.entries()) {
        if (e.key.type != assets::kResourceTypeGfx) continue;
        std::vector<uint8_t> raw;
        GfxMovie gm;
        std::string gerr;
        if (!ui_pkg.read_entry(e, raw, gerr) || !parse_gfx_movie(raw, gm, gerr)) {
            continue;
        }
        ++movie_count_;

        for (const auto& sym : gm.symbols) {
            if (!sym.class_name.empty()) {
                symbols_.emplace(sym.class_name, e.key.instance);
            }
        }

        // Resolve external image ID -> real UI.package DDS key via fnv64(stem).
        struct ImgEntry {
            core::TgiKey key;
            std::string filename;
            uint16_t w, h;
        };
        std::unordered_map<uint16_t, ImgEntry> img_map;
        for (const auto& img : gm.external_images) {
            const std::string stem = strip_dds_ext(img.filename);
            const uint64_t hash = core::fnv64(stem);
            auto it = dds_by_inst.find(hash);
            if (it != dds_by_inst.end()) {
                ++resolved_images_;
                img_map.emplace(img.character_id, ImgEntry{it->second, img.filename, img.width, img.height});
            } else {
                ++missed_images_;
            }
        }

        for (const auto& sub : gm.sub_images) {
            auto it = img_map.find(sub.external_image_id);
            if (it == img_map.end()) continue;
            sprites_.push_back(ResolvedSprite{
                e.key.instance,
                sub.character_id,
                it->second.key,
                it->second.filename,
                it->second.w,
                it->second.h,
                sub.x1, sub.y1, sub.x2, sub.y2,
            });
        }
    }

    if (movie_count_ == 0) {
        error = "No readable GFX movies found in UI.package";
        return false;
    }
    return true;
}

uint64_t GfxSpriteAtlas::find_movie_by_symbol(const std::string& class_name) const noexcept {
    auto it = symbols_.find(class_name);
    return (it != symbols_.end()) ? it->second : 0;
}

} // namespace opents4::gfx
