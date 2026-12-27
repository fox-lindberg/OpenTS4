// src/assets/rle.cpp
//
// Implementation of the clean-room Sims 4 RLE2 (0x3453CF95) decoder.
//
// Binary layout (verified against ClientFullBuild6..8.package):
//   0x00: char[4] fourcc   ("DXT5")
//   0x04: char[4] version  ("RLE2")
//   0x08: u16 width, u16 height, u16 mip_count, u16 reserved
//   0x10: MipHeader mips[mip_count] (20 bytes each):
//           u32 offset_cmd            (u16 tokens: op = cmd & 3, count = cmd >> 2)
//           u32 offset_rgb_endpoints  (4 bytes per op1/op2 block)
//           u32 offset_rgb_indices    (4 bytes per op1/op2 block)
//           u32 offset_alpha_endpoints(2 bytes per op1 block)
//           u32 offset_alpha_indices  (6 bytes per op1 block)
//   op == 0: count transparent zeroed blocks
//   op == 1: count translucent DXT5 blocks (full alpha + color streams)
//   op == 2: count opaque DXT5 blocks (alpha = 255, color streams only)

#include "assets/rle.hpp"

#include <algorithm>
#include <array>
#include <cstring>

namespace opents4::assets {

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

inline uint64_t read_u48_le(const uint8_t* p) noexcept {
    return static_cast<uint64_t>(p[0])
         | (static_cast<uint64_t>(p[1]) << 8)
         | (static_cast<uint64_t>(p[2]) << 16)
         | (static_cast<uint64_t>(p[3]) << 24)
         | (static_cast<uint64_t>(p[4]) << 32)
         | (static_cast<uint64_t>(p[5]) << 40);
}

inline void rgb565_to_rgb8(uint16_t c, uint8_t& r, uint8_t& g, uint8_t& b) noexcept {
    const uint32_t r5 = (c >> 11) & 0x1Fu;
    const uint32_t g6 = (c >> 5) & 0x3Fu;
    const uint32_t b5 = c & 0x1Fu;
    r = static_cast<uint8_t>((r5 << 3) | (r5 >> 2));
    g = static_cast<uint8_t>((g6 << 2) | (g6 >> 4));
    b = static_cast<uint8_t>((b5 << 3) | (b5 >> 2));
}

// Decode a single 4x4 BC3/DXT5 block into RGBA8 output buffer at block (bx, by).
void decode_bc3_block(
    const uint8_t* alpha_ep,  // 2 bytes (or nullptr for opaque 255)
    const uint8_t* alpha_idx, // 6 bytes (or nullptr for opaque 255)
    const uint8_t* rgb_ep,    // 4 bytes
    const uint8_t* rgb_idx,   // 4 bytes
    uint32_t bx,
    uint32_t by,
    uint32_t width,
    uint32_t height,
    std::vector<uint8_t>& rgba
) noexcept {
    // 1. Build 8-entry alpha palette.
    std::array<uint8_t, 8> ap{};
    if (alpha_ep && alpha_idx) {
        const uint8_t a0 = alpha_ep[0];
        const uint8_t a1 = alpha_ep[1];
        ap[0] = a0;
        ap[1] = a1;
        if (a0 > a1) {
            for (int i = 1; i <= 6; ++i) {
                ap[i + 1] = static_cast<uint8_t>(((7 - i) * a0 + i * a1 + 3) / 7);
            }
        } else {
            for (int i = 1; i <= 4; ++i) {
                ap[i + 1] = static_cast<uint8_t>(((5 - i) * a0 + i * a1 + 2) / 5);
            }
            ap[6] = 0;
            ap[7] = 255;
        }
    } else {
        ap.fill(255);
    }
    const uint64_t a_bits = (alpha_ep && alpha_idx) ? read_u48_le(alpha_idx) : 0;

    // 2. Build 4-entry RGB palette (BC3 always uses 4-color interpolation).
    const uint16_t c0 = read_u16_le(rgb_ep);
    const uint16_t c1 = read_u16_le(rgb_ep + 2);
    uint8_t pal[4][3]{};
    rgb565_to_rgb8(c0, pal[0][0], pal[0][1], pal[0][2]);
    rgb565_to_rgb8(c1, pal[1][0], pal[1][1], pal[1][2]);
    for (int ch = 0; ch < 3; ++ch) {
        pal[2][ch] = static_cast<uint8_t>((2 * pal[0][ch] + pal[1][ch] + 1) / 3);
        pal[3][ch] = static_cast<uint8_t>((pal[0][ch] + 2 * pal[1][ch] + 1) / 3);
    }
    const uint32_t c_bits = read_u32_le(rgb_idx);

    // 3. Emit 4x4 texels clipped to image bounds.
    const uint32_t base_x = bx * 4;
    const uint32_t base_y = by * 4;
    for (uint32_t py = 0; py < 4; ++py) {
        const uint32_t y = base_y + py;
        if (y >= height) continue;
        for (uint32_t px = 0; px < 4; ++px) {
            const uint32_t x = base_x + px;
            if (x >= width) continue;
            const uint32_t t = py * 4 + px;
            const uint32_t ci = (c_bits >> (t * 2)) & 0x3u;
            const uint32_t ai = (a_bits >> (t * 3)) & 0x7u;
            const size_t dst = (static_cast<size_t>(y) * width + x) * 4;
            rgba[dst + 0] = pal[ci][0];
            rgba[dst + 1] = pal[ci][1];
            rgba[dst + 2] = pal[ci][2];
            rgba[dst + 3] = ap[ai];
        }
    }
}

} // namespace

bool decode_rle2_rgba(
    std::span<const uint8_t> data,
    Rle2Header& header_out,
    std::vector<uint8_t>& rgba_out,
    std::string& error
) {
    header_out = {};
    rgba_out.clear();

    if (data.size() < 16 + 20) {
        error = "RLE2 payload too small";
        return false;
    }
    if (std::memcmp(data.data(), "DXT5", 4) != 0 ||
        std::memcmp(data.data() + 4, "RLE2", 4) != 0) {
        error = "RLE2 invalid magic (expected DXT5/RLE2)";
        return false;
    }

    const uint16_t width = read_u16_le(data.data() + 8);
    const uint16_t height = read_u16_le(data.data() + 10);
    const uint16_t mip_count = read_u16_le(data.data() + 12);
    if (width == 0 || height == 0 || mip_count == 0) {
        error = "RLE2 invalid dimensions or mip count";
        return false;
    }
    if (16u + static_cast<size_t>(mip_count) * 20u > data.size()) {
        error = "RLE2 mip table out of bounds";
        return false;
    }

    // Read mip 0 stream start offsets.
    const uint32_t off_cmd     = read_u32_le(data.data() + 16);
    const uint32_t off_rgb_ep  = read_u32_le(data.data() + 20);
    const uint32_t off_rgb_idx = read_u32_le(data.data() + 24);
    const uint32_t off_a_ep    = read_u32_le(data.data() + 28);
    const uint32_t off_a_idx   = read_u32_le(data.data() + 32);

    // Mip 0 stream ends are mip 1 start offsets (or end of next stream if mip_count == 1).
    const uint32_t end_cmd     = (mip_count > 1) ? read_u32_le(data.data() + 36) : off_rgb_ep;
    const uint32_t end_rgb_ep  = (mip_count > 1) ? read_u32_le(data.data() + 40) : off_rgb_idx;
    const uint32_t end_rgb_idx = (mip_count > 1) ? read_u32_le(data.data() + 44) : off_a_ep;
    const uint32_t end_a_ep    = (mip_count > 1) ? read_u32_le(data.data() + 48) : off_a_idx;
    const uint32_t end_a_idx   = (mip_count > 1) ? read_u32_le(data.data() + 52) : static_cast<uint32_t>(data.size());

    if (end_cmd > data.size() || end_rgb_ep > data.size() || end_rgb_idx > data.size() ||
        end_a_ep > data.size() || end_a_idx > data.size()) {
        error = "RLE2 mip 0 stream offsets out of bounds";
        return false;
    }

    const uint32_t blocks_x = (width + 3u) / 4u;
    const uint32_t blocks_y = (height + 3u) / 4u;
    const uint32_t total_blocks = blocks_x * blocks_y;

    rgba_out.assign(static_cast<size_t>(width) * height * 4u, 0);

    size_t p_cmd = off_cmd;
    size_t p_rgb_ep = off_rgb_ep;
    size_t p_rgb_idx = off_rgb_idx;
    size_t p_a_ep = off_a_ep;
    size_t p_a_idx = off_a_idx;
    uint32_t block_i = 0;

    while (p_cmd + 2 <= end_cmd && block_i < total_blocks) {
        const uint16_t token = read_u16_le(data.data() + p_cmd);
        p_cmd += 2;
        const uint16_t op = token & 3u;
        const uint32_t count = token >> 2;

        if (op == 0) {
            // Transparent run — RGBA buffer is already zero-initialized.
            block_i = std::min(block_i + count, total_blocks);
        } else if (op == 1) {
            // Translucent DXT5 blocks (full alpha + RGB).
            for (uint32_t n = 0; n < count && block_i < total_blocks; ++n, ++block_i) {
                if (p_rgb_ep + 4 > end_rgb_ep || p_rgb_idx + 4 > end_rgb_idx ||
                    p_a_ep + 2 > end_a_ep || p_a_idx + 6 > end_a_idx) {
                    error = "RLE2 translucent stream underrun";
                    return false;
                }
                const uint32_t bx = block_i % blocks_x;
                const uint32_t by = block_i / blocks_x;
                decode_bc3_block(
                    data.data() + p_a_ep, data.data() + p_a_idx,
                    data.data() + p_rgb_ep, data.data() + p_rgb_idx,
                    bx, by, width, height, rgba_out
                );
                p_rgb_ep += 4;
                p_rgb_idx += 4;
                p_a_ep += 2;
                p_a_idx += 6;
            }
        } else if (op == 2) {
            // Opaque DXT5 blocks (alpha = 255, RGB stream only).
            for (uint32_t n = 0; n < count && block_i < total_blocks; ++n, ++block_i) {
                if (p_rgb_ep + 4 > end_rgb_ep || p_rgb_idx + 4 > end_rgb_idx) {
                    error = "RLE2 opaque stream underrun";
                    return false;
                }
                const uint32_t bx = block_i % blocks_x;
                const uint32_t by = block_i / blocks_x;
                decode_bc3_block(
                    nullptr, nullptr,
                    data.data() + p_rgb_ep, data.data() + p_rgb_idx,
                    bx, by, width, height, rgba_out
                );
                p_rgb_ep += 4;
                p_rgb_idx += 4;
            }
        } else {
            error = "RLE2 unknown command opcode";
            return false;
        }
    }

    header_out.width = width;
    header_out.height = height;
    header_out.mip_count = mip_count;
    return true;
}

} // namespace opents4::assets
