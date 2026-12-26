// src/assets/gfx.cpp
//
// Implementation of the clean-room Scaleform GFX / SWF header decoder.

#include "assets/gfx.hpp"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <unordered_set>

namespace opents4::assets {

namespace {

inline uint16_t read_u16_le(const uint8_t* ptr) noexcept {
    return static_cast<uint16_t>(ptr[0]) | (static_cast<uint16_t>(ptr[1]) << 8);
}

inline uint32_t read_u32_le(const uint8_t* ptr) noexcept {
    return static_cast<uint32_t>(ptr[0])
         | (static_cast<uint32_t>(ptr[1]) << 8)
         | (static_cast<uint32_t>(ptr[2]) << 16)
         | (static_cast<uint32_t>(ptr[3]) << 24);
}

// Minimal MSB-first bitstream reader for SWF RECT fields.
class BitReader {
public:
    explicit BitReader(std::span<const uint8_t> bytes) noexcept : bytes_(bytes) {}

    uint32_t read_unsigned(unsigned nbits) noexcept {
        uint32_t out = 0;
        for (unsigned i = 0; i < nbits; ++i) {
            const size_t byte_idx = bit_pos_ >> 3;
            const unsigned bit_idx = 7 - (bit_pos_ & 7);
            if (byte_idx < bytes_.size()) {
                out = (out << 1) | ((bytes_[byte_idx] >> bit_idx) & 1u);
            } else {
                out <<= 1;
            }
            ++bit_pos_;
        }
        return out;
    }

    int32_t read_signed(unsigned nbits) noexcept {
        if (nbits == 0) return 0;
        const uint32_t raw = read_unsigned(nbits);
        const uint32_t sign_bit = 1u << (nbits - 1);
        if ((raw & sign_bit) != 0) {
            return static_cast<int32_t>(raw | (~0u << nbits));
        }
        return static_cast<int32_t>(raw);
    }

    [[nodiscard]] size_t bytes_consumed() const noexcept {
        return (bit_pos_ + 7) >> 3;
    }

private:
    std::span<const uint8_t> bytes_;
    size_t bit_pos_ = 0;
};

void scan_dds_refs(std::span<const uint8_t> data, std::vector<std::string>& out) {
    // Scan conservatively within the first 256 KB where Scaleform stores external image tags.
    const size_t limit = std::min<size_t>(data.size(), 262'144);
    std::unordered_set<std::string> seen;
    for (size_t i = 0; i + 4 <= limit; ++i) {
        if (data[i] == '.' && data[i + 1] == 'd' && data[i + 2] == 'd' && data[i + 3] == 's') {
            size_t start = i;
            while (start > 0 && (std::isalnum(data[start - 1]) || data[start - 1] == '_' ||
                                 data[start - 1] == '-' || data[start - 1] == '/')) {
                --start;
            }
            if (i > start) {
                std::string ref(reinterpret_cast<const char*>(data.data() + start), (i + 4) - start);
                if (seen.insert(ref).second) {
                    out.push_back(std::move(ref));
                }
            }
        }
    }
}

} // namespace

bool parse_gfx_header(std::span<const uint8_t> data, GfxHeader& out, std::string& error) {
    out = {};
    if (data.size() < 12) {
        error = "GFX payload too small for header";
        return false;
    }

    out.magic.assign(reinterpret_cast<const char*>(data.data()), 3);
    if (out.magic != "GFX" && out.magic != "CFX" && out.magic != "FWS" && out.magic != "CWS") {
        error = "Invalid GFX/SWF magic: '" + out.magic + "'";
        return false;
    }

    out.version = data[3];
    out.file_length = read_u32_le(data.data() + 4);

    if (out.magic == "CFX" || out.magic == "CWS") {
        // Compressed SWF/GFX body requires zlib inflation before reading RECT.
        return true;
    }

    BitReader br(data.subspan(8));
    const unsigned nbits = br.read_unsigned(5);
    if (nbits == 0 || nbits > 31) {
        error = "Invalid SWF RECT bit width";
        return false;
    }
    const int32_t xmin = br.read_signed(nbits);
    const int32_t xmax = br.read_signed(nbits);
    const int32_t ymin = br.read_signed(nbits);
    const int32_t ymax = br.read_signed(nbits);
    out.stage_width = static_cast<float>(xmax - xmin) / 20.0f;
    out.stage_height = static_cast<float>(ymax - ymin) / 20.0f;

    const size_t after_rect = 8 + br.bytes_consumed();
    if (after_rect + 4 <= data.size()) {
        const uint16_t raw_fps = read_u16_le(data.data() + after_rect);
        out.frame_rate = static_cast<float>(raw_fps) / 256.0f;
        out.frame_count = read_u16_le(data.data() + after_rect + 2);
    }

    scan_dds_refs(data, out.dds_refs);
    return true;
}

} // namespace opents4::assets
