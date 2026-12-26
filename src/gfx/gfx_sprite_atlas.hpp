// src/gfx/gfx_sprite_atlas.hpp
//
// Indexes all Scaleform GFx movies inside UI.package, resolving every
// DefineExternalImage2 (.dds filename) via FNV-64(stem) directly to its real
// DDS resource inside UI.package and mapping all DefineSubImage UV rectangles.

#pragma once

#include "assets/dbpf.hpp"
#include "core/hash.hpp"

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace opents4::gfx {

struct ResolvedSprite {
    uint64_t movie_instance = 0;
    uint16_t sub_image_id = 0;
    core::TgiKey dds_key{};
    std::string dds_filename;
    uint16_t atlas_w = 0;
    uint16_t atlas_h = 0;
    uint16_t x1 = 0, y1 = 0, x2 = 0, y2 = 0;
};

class GfxSpriteAtlas {
public:
    // Scan UI.package and resolve all GFX external images -> DDS TGI keys.
    [[nodiscard]] bool build_from_ui_package(
        const assets::DbpfPackage& ui_pkg,
        std::string& error
    );

    [[nodiscard]] size_t movie_count() const noexcept { return movie_count_; }
    [[nodiscard]] size_t resolved_image_count() const noexcept { return resolved_images_; }
    [[nodiscard]] size_t missed_image_count() const noexcept { return missed_images_; }
    [[nodiscard]] size_t sprite_count() const noexcept { return sprites_.size(); }
    [[nodiscard]] size_t symbol_count() const noexcept { return symbols_.size(); }

    [[nodiscard]] const std::vector<ResolvedSprite>& sprites() const noexcept { return sprites_; }

    // Look up the movie instance defining a given AS3 SymbolClass name.
    [[nodiscard]] uint64_t find_movie_by_symbol(const std::string& class_name) const noexcept;

private:
    size_t movie_count_ = 0;
    size_t resolved_images_ = 0;
    size_t missed_images_ = 0;
    std::vector<ResolvedSprite> sprites_;
    std::unordered_map<std::string, uint64_t> symbols_;
};

} // namespace opents4::gfx
