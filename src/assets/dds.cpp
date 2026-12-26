// src/assets/dds.cpp
//
// Bounds-checked DDS / EA DST 128-byte header parser and mip-0 RGBA8 decoder
// supporting uncompressed 32-bit RGBA/BGRA and ATI2 (BC5 two-channel) blocks.

#include "assets/dds.hpp"

#include <algorithm>
#include <cstring>

namespace opents4::assets {

namespace {

inline uint32_t read_u32_le(const uint8_t* ptr) noexcept {
    return static_cast<uint32_t>(ptr[0])
         | (static_cast<uint32_t>(ptr[1]) << 8)
         | (static_cast<uint32_t>(ptr[2]) << 16)
         | (static_cast<uint32_t>(ptr[3]) << 24);
}

// Decode one 8-byte BC4/BC5 interpolated single-channel 4x4 block.
void decode_bc4_block(const uint8_t* src, uint8_t out_vals[16]) noexcept {
    const uint8_t a0 = src[0];
    const uint8_t a1 = src[1];
    uint8_t palette[8];
    palette[0] = a0;
    palette[1] = a1;
    if (a0 > a1) {
        for (int i = 1; i <= 6; ++i) {
            palette[i + 1] = static_cast<uint8_t>(((7 - i) * a0 + i * a1) / 7);
        }
    } else {
        for (int i = 1; i <= 4; ++i) {
            palette[i + 1] = static_cast<uint8_t>(((5 - i) * a0 + i * a1) / 5);
        }
        palette[6] = 0;
        palette[7] = 255;
    }

    uint64_t bits = 0;
    for (int i = 0; i < 6; ++i) {
        bits |= static_cast<uint64_t>(src[2 + i]) << (i * 8);
    }
    for (int i = 0; i < 16; ++i) {
        out_vals[i] = palette[(bits >> (i * 3)) & 0x7u];
    }
}

// Expand RGB565 to RGB888.
inline void rgb565_to_rgb8(uint16_t c, uint8_t& r, uint8_t& g, uint8_t& b) noexcept {
    r = static_cast<uint8_t>(((c >> 11) & 0x1Fu) * 255u / 31u);
    g = static_cast<uint8_t>(((c >> 5) & 0x3Fu) * 255u / 63u);
    b = static_cast<uint8_t>((c & 0x1Fu) * 255u / 31u);
}

// Decode one DXT1 color block (4 bytes endpoints + 4 bytes 2-bit indices).
void decode_dxt1_color(
    const uint8_t* endpoints,
    const uint8_t* indices,
    bool allow_transparent,
    uint8_t out_rgba[16 * 4]
) noexcept {
    const uint16_t c0 = static_cast<uint16_t>(endpoints[0]) | (static_cast<uint16_t>(endpoints[1]) << 8);
    const uint16_t c1 = static_cast<uint16_t>(endpoints[2]) | (static_cast<uint16_t>(endpoints[3]) << 8);

    uint8_t pal[4][4]{};
    rgb565_to_rgb8(c0, pal[0][0], pal[0][1], pal[0][2]); pal[0][3] = 255;
    rgb565_to_rgb8(c1, pal[1][0], pal[1][1], pal[1][2]); pal[1][3] = 255;

    if (c0 > c1 || !allow_transparent) {
        for (int k = 0; k < 3; ++k) {
            pal[2][k] = static_cast<uint8_t>((2 * pal[0][k] + pal[1][k]) / 3);
            pal[3][k] = static_cast<uint8_t>((pal[0][k] + 2 * pal[1][k]) / 3);
        }
        pal[2][3] = 255;
        pal[3][3] = 255;
    } else {
        for (int k = 0; k < 3; ++k) {
            pal[2][k] = static_cast<uint8_t>((pal[0][k] + pal[1][k]) / 2);
            pal[3][k] = 0;
        }
        pal[2][3] = 255;
        pal[3][3] = 0;
    }

    const uint32_t bits = static_cast<uint32_t>(indices[0])
                        | (static_cast<uint32_t>(indices[1]) << 8)
                        | (static_cast<uint32_t>(indices[2]) << 16)
                        | (static_cast<uint32_t>(indices[3]) << 24);
    for (int i = 0; i < 16; ++i) {
        const uint32_t idx = (bits >> (i * 2)) & 0x3u;
        out_rgba[i * 4 + 0] = pal[idx][0];
        out_rgba[i * 4 + 1] = pal[idx][1];
        out_rgba[i * 4 + 2] = pal[idx][2];
        out_rgba[i * 4 + 3] = pal[idx][3];
    }
}

} // namespace

bool parse_dds_header(std::span<const uint8_t> data, DdsHeader& out, std::string& error) {
    out = {};
    if (data.size() < 128) {
        error = "DDS payload too small (expected at least 128 bytes)";
        return false;
    }
    if (std::memcmp(data.data(), "DDS ", 4) != 0) {
        error = "Invalid DDS magic (expected 'DDS ')";
        return false;
    }
    const uint32_t header_size = read_u32_le(data.data() + 4);
    if (header_size != 124) {
        error = "Unexpected DDS header size: " + std::to_string(header_size);
        return false;
    }

    out.height = read_u32_le(data.data() + 12);
    out.width = read_u32_le(data.data() + 16);
    out.pitch_or_linear_size = read_u32_le(data.data() + 20);
    out.mip_map_count = read_u32_le(data.data() + 28);
    out.pixel_flags = read_u32_le(data.data() + 80);
    out.fourcc.assign(reinterpret_cast<const char*>(data.data() + 84), 4);
    out.rgb_bit_count = read_u32_le(data.data() + 88);
    out.r_mask = read_u32_le(data.data() + 92);
    out.g_mask = read_u32_le(data.data() + 96);
    out.b_mask = read_u32_le(data.data() + 100);
    out.a_mask = read_u32_le(data.data() + 104);
    out.data_offset = 128;
    return true;
}

bool decode_dds_rgba(
    std::span<const uint8_t> data,
    DdsHeader& header_out,
    std::vector<uint8_t>& rgba_out,
    std::string& error
) {
    if (!parse_dds_header(data, header_out, error)) {
        return false;
    }
    if (header_out.width == 0 || header_out.height == 0 ||
        header_out.width > 8192 || header_out.height > 8192) {
        error = "DDS dimensions out of supported range";
        return false;
    }

    const size_t pixel_count = static_cast<size_t>(header_out.width) * static_cast<size_t>(header_out.height);
    const std::span<const uint8_t> src = data.subspan(header_out.data_offset);

    // Case 1: Uncompressed 32-bit BGRA / RGBA (common in UI.package).
    if (header_out.rgb_bit_count == 32 && (header_out.pixel_flags & 0x40u) != 0) {
        if (src.size() < pixel_count * 4) {
            error = "Uncompressed 32-bit DDS payload truncated";
            return false;
        }
        rgba_out.resize(pixel_count * 4);
        const bool is_bgra = (header_out.r_mask == 0x00FF0000u);
        for (size_t i = 0; i < pixel_count; ++i) {
            const size_t off = i * 4;
            if (is_bgra) {
                rgba_out[off + 0] = src[off + 2];
                rgba_out[off + 1] = src[off + 1];
                rgba_out[off + 2] = src[off + 0];
                rgba_out[off + 3] = src[off + 3];
            } else {
                rgba_out[off + 0] = src[off + 0];
                rgba_out[off + 1] = src[off + 1];
                rgba_out[off + 2] = src[off + 2];
                rgba_out[off + 3] = src[off + 3];
            }
        }
        return true;
    }

    // Case 2: ATI2 / BC5 (used by 620/732 UI.package atlases — grayscale/alpha pairs or RG channels).
    if (header_out.fourcc == "ATI2") {
        const uint32_t bw = (header_out.width + 3) / 4;
        const uint32_t bh = (header_out.height + 3) / 4;
        const size_t required = static_cast<size_t>(bw) * static_cast<size_t>(bh) * 16;
        if (src.size() < required) {
            error = "ATI2/BC5 DDS payload truncated";
            return false;
        }
        rgba_out.assign(pixel_count * 4, 255);
        for (uint32_t by = 0; by < bh; ++by) {
            for (uint32_t bx = 0; bx < bw; ++bx) {
                const uint8_t* block = src.data() + (static_cast<size_t>(by) * bw + bx) * 16;
                uint8_t ch0[16];
                uint8_t ch1[16];
                decode_bc4_block(block, ch0);
                decode_bc4_block(block + 8, ch1);
                for (uint32_t py = 0; py < 4; ++py) {
                    const uint32_t y = by * 4 + py;
                    if (y >= header_out.height) continue;
                    for (uint32_t px = 0; px < 4; ++px) {
                        const uint32_t x = bx * 4 + px;
                        if (x >= header_out.width) continue;
                        const size_t dst = (static_cast<size_t>(y) * header_out.width + x) * 4;
                        const uint8_t v = ch0[py * 4 + px];
                        const uint8_t a = ch1[py * 4 + px];
                        rgba_out[dst + 0] = v;
                        rgba_out[dst + 1] = a;
                        rgba_out[dst + 2] = 255;
                        rgba_out[dst + 3] = 255;
                    }
                }
            }
        }
        return true;
    }

    // Compute total 4x4 block count across all mip levels (EA DST1/DST5 interleaves
    // planes across the entire mip chain, not just mip 0).
    auto compute_total_blocks = [](uint32_t w, uint32_t h, uint32_t mips) noexcept -> size_t {
        const uint32_t count = (mips == 0) ? 1u : mips;
        size_t total = 0;
        for (uint32_t i = 0; i < count; ++i) {
            const uint32_t mw = std::max(1u, w >> i);
            const uint32_t mh = std::max(1u, h >> i);
            total += static_cast<size_t>((mw + 3) / 4) * static_cast<size_t>((mh + 3) / 4);
        }
        return total;
    };

    // Case 3: DXT1 / EA DST1 (8 bytes per 4x4 block).
    if (header_out.fourcc == "DXT1" || header_out.fourcc == "DST1") {
        const uint32_t bw = (header_out.width + 3) / 4;
        const uint32_t bh = (header_out.height + 3) / 4;
        const bool shuffled = (header_out.fourcc == "DST1");
        const size_t total_blocks = shuffled
            ? compute_total_blocks(header_out.width, header_out.height, header_out.mip_map_count)
            : (static_cast<size_t>(bw) * static_cast<size_t>(bh));
        if (src.size() < total_blocks * 8) {
            error = "DXT1/DST1 DDS payload truncated";
            return false;
        }
        rgba_out.assign(pixel_count * 4, 255);
        for (uint32_t by = 0; by < bh; ++by) {
            for (uint32_t bx = 0; bx < bw; ++bx) {
                const size_t bi = static_cast<size_t>(by) * bw + bx;
                const uint8_t* ep = shuffled ? (src.data() + bi * 4) : (src.data() + bi * 8);
                const uint8_t* idx = shuffled ? (src.data() + total_blocks * 4 + bi * 4)
                                              : (src.data() + bi * 8 + 4);
                uint8_t block_rgba[16 * 4];
                decode_dxt1_color(ep, idx, true, block_rgba);
                for (uint32_t py = 0; py < 4; ++py) {
                    const uint32_t y = by * 4 + py;
                    if (y >= header_out.height) continue;
                    for (uint32_t px = 0; px < 4; ++px) {
                        const uint32_t x = bx * 4 + px;
                        if (x >= header_out.width) continue;
                        const size_t dst = (static_cast<size_t>(y) * header_out.width + x) * 4;
                        const size_t si = (py * 4 + px) * 4;
                        std::memcpy(rgba_out.data() + dst, block_rgba + si, 4);
                    }
                }
            }
        }
        return true;
    }

    // Case 4: DXT5 / EA DST5 (16 bytes per 4x4 block).
    if (header_out.fourcc == "DXT5" || header_out.fourcc == "DST5") {
        const uint32_t bw = (header_out.width + 3) / 4;
        const uint32_t bh = (header_out.height + 3) / 4;
        const bool shuffled = (header_out.fourcc == "DST5");
        const size_t total_blocks = shuffled
            ? compute_total_blocks(header_out.width, header_out.height, header_out.mip_map_count)
            : (static_cast<size_t>(bw) * static_cast<size_t>(bh));
        if (src.size() < total_blocks * 16) {
            error = "DXT5/DST5 DDS payload truncated";
            return false;
        }
        // EA DST5 plane layout (all mips concatenated per plane):
        //   [alpha_ep: N*2] [color_ep: N*4] [alpha_idx: N*6] [color_idx: N*4]
        const uint8_t* a_ep_base = src.data();
        const uint8_t* c_ep_base = src.data() + total_blocks * 2;
        const uint8_t* a_idx_base = src.data() + total_blocks * 6;
        const uint8_t* c_idx_base = src.data() + total_blocks * 12;

        rgba_out.assign(pixel_count * 4, 255);
        for (uint32_t by = 0; by < bh; ++by) {
            for (uint32_t bx = 0; bx < bw; ++bx) {
                const size_t bi = static_cast<size_t>(by) * bw + bx;
                uint8_t alpha_block[8];
                const uint8_t* c_ep = nullptr;
                const uint8_t* c_idx = nullptr;
                if (shuffled) {
                    std::memcpy(alpha_block, a_ep_base + bi * 2, 2);
                    std::memcpy(alpha_block + 2, a_idx_base + bi * 6, 6);
                    c_ep = c_ep_base + bi * 4;
                    c_idx = c_idx_base + bi * 4;
                } else {
                    const uint8_t* blk = src.data() + bi * 16;
                    std::memcpy(alpha_block, blk, 8);
                    c_ep = blk + 8;
                    c_idx = blk + 12;
                }
                uint8_t alphas[16];
                decode_bc4_block(alpha_block, alphas);
                uint8_t block_rgba[16 * 4];
                decode_dxt1_color(c_ep, c_idx, false, block_rgba);
                for (uint32_t py = 0; py < 4; ++py) {
                    const uint32_t y = by * 4 + py;
                    if (y >= header_out.height) continue;
                    for (uint32_t px = 0; px < 4; ++px) {
                        const uint32_t x = bx * 4 + px;
                        if (x >= header_out.width) continue;
                        const size_t dst = (static_cast<size_t>(y) * header_out.width + x) * 4;
                        const size_t p = py * 4 + px;
                        rgba_out[dst + 0] = block_rgba[p * 4 + 0];
                        rgba_out[dst + 1] = block_rgba[p * 4 + 1];
                        rgba_out[dst + 2] = block_rgba[p * 4 + 2];
                        rgba_out[dst + 3] = alphas[p];
                    }
                }
            }
        }
        return true;
    }

    error = "Unsupported DDS format: fourcc='" + header_out.fourcc
            + "' bpp=" + std::to_string(header_out.rgb_bit_count);
    return false;
}

} // namespace opents4::assets
