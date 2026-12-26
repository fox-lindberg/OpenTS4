// src/gfx/swf_stream.hpp
//
// Bounds-checked SWF / Scaleform GFx binary & bit-level reader.
// Clean-room parser for RECT, MATRIX, tag headers, and Pascal/C strings
// used across all 258 uncompressed .gfx UI movies in UI.package.

#pragma once

#include <cstdint>
#include <span>
#include <string>

namespace opents4::gfx {

struct SwfRect {
    int32_t x_min_twips = 0;
    int32_t x_max_twips = 0;
    int32_t y_min_twips = 0;
    int32_t y_max_twips = 0;

    [[nodiscard]] float width_px() const noexcept { return static_cast<float>(x_max_twips - x_min_twips) / 20.0f; }
    [[nodiscard]] float height_px() const noexcept { return static_cast<float>(y_max_twips - y_min_twips) / 20.0f; }
};

struct SwfTagHeader {
    uint16_t tag_id = 0;
    uint32_t length = 0;
};

class SwfReader {
public:
    explicit SwfReader(std::span<const uint8_t> data) noexcept : data_(data) {}

    [[nodiscard]] size_t tell() const noexcept { return pos_; }
    [[nodiscard]] size_t size() const noexcept { return data_.size(); }
    [[nodiscard]] size_t remaining() const noexcept { return (pos_ <= data_.size()) ? (data_.size() - pos_) : 0; }
    [[nodiscard]] const uint8_t* ptr() const noexcept { return data_.data() + pos_; }

    bool seek(size_t pos) noexcept;
    bool skip(size_t n) noexcept;

    bool read_u8(uint8_t& out) noexcept;
    bool read_u16(uint16_t& out) noexcept;
    bool read_u32(uint32_t& out) noexcept;
    bool read_cstr(std::string& out);
    bool read_pstr(std::string& out);
    bool read_rect(SwfRect& out) noexcept;
    bool read_tag_header(SwfTagHeader& out) noexcept;

private:
    std::span<const uint8_t> data_;
    size_t pos_ = 0;
};

} // namespace opents4::gfx
