// src/gfx/swf_stream.cpp
//
// Implementation of the bounds-checked SWF / Scaleform GFx reader.

#include "gfx/swf_stream.hpp"

namespace opents4::gfx {

namespace {

class BitCursor {
public:
    BitCursor(const uint8_t* data, size_t max_bytes) noexcept : data_(data), max_bytes_(max_bytes) {}

    bool read_ub(uint32_t nbits, uint32_t& out) noexcept {
        out = 0;
        for (uint32_t i = 0; i < nbits; ++i) {
            const size_t byte_idx = bit_pos_ >> 3;
            if (byte_idx >= max_bytes_) return false;
            const uint32_t bit = (data_[byte_idx] >> (7u - (bit_pos_ & 7u))) & 1u;
            out = (out << 1) | bit;
            ++bit_pos_;
        }
        return true;
    }

    bool read_sb(uint32_t nbits, int32_t& out) noexcept {
        if (nbits == 0) {
            out = 0;
            return true;
        }
        uint32_t raw = 0;
        if (!read_ub(nbits, raw)) return false;
        const uint32_t sign_bit = 1u << (nbits - 1u);
        if (raw & sign_bit) {
            raw |= (~0u << (nbits - 1u));
        }
        out = static_cast<int32_t>(raw);
        return true;
    }

    [[nodiscard]] size_t bytes_consumed() const noexcept {
        return (bit_pos_ + 7u) >> 3;
    }

private:
    const uint8_t* data_;
    size_t max_bytes_;
    size_t bit_pos_ = 0;
};

} // namespace

bool SwfReader::seek(size_t pos) noexcept {
    if (pos > data_.size()) return false;
    pos_ = pos;
    return true;
}

bool SwfReader::skip(size_t n) noexcept {
    if (n > remaining()) return false;
    pos_ += n;
    return true;
}

bool SwfReader::read_u8(uint8_t& out) noexcept {
    if (remaining() < 1) return false;
    out = data_[pos_++];
    return true;
}

bool SwfReader::read_u16(uint16_t& out) noexcept {
    if (remaining() < 2) return false;
    out = static_cast<uint16_t>(data_[pos_])
        | (static_cast<uint16_t>(data_[pos_ + 1]) << 8);
    pos_ += 2;
    return true;
}

bool SwfReader::read_u32(uint32_t& out) noexcept {
    if (remaining() < 4) return false;
    out = static_cast<uint32_t>(data_[pos_])
        | (static_cast<uint32_t>(data_[pos_ + 1]) << 8)
        | (static_cast<uint32_t>(data_[pos_ + 2]) << 16)
        | (static_cast<uint32_t>(data_[pos_ + 3]) << 24);
    pos_ += 4;
    return true;
}

bool SwfReader::read_cstr(std::string& out) {
    const size_t start = pos_;
    while (pos_ < data_.size() && data_[pos_] != 0) {
        ++pos_;
    }
    if (pos_ >= data_.size()) return false;
    out.assign(reinterpret_cast<const char*>(data_.data() + start), pos_ - start);
    ++pos_; // consume NUL
    return true;
}

bool SwfReader::read_pstr(std::string& out) {
    uint8_t len = 0;
    if (!read_u8(len) || remaining() < len) return false;
    out.assign(reinterpret_cast<const char*>(data_.data() + pos_), len);
    pos_ += len;
    return true;
}

bool SwfReader::read_rect(SwfRect& out) noexcept {
    BitCursor bc(data_.data() + pos_, remaining());
    uint32_t nbits = 0;
    if (!bc.read_ub(5, nbits)) return false;
    if (!bc.read_sb(nbits, out.x_min_twips) ||
        !bc.read_sb(nbits, out.x_max_twips) ||
        !bc.read_sb(nbits, out.y_min_twips) ||
        !bc.read_sb(nbits, out.y_max_twips)) {
        return false;
    }
    return skip(bc.bytes_consumed());
}

bool SwfReader::read_tag_header(SwfTagHeader& out) noexcept {
    uint16_t code = 0;
    if (!read_u16(code)) return false;
    out.tag_id = code >> 6;
    const uint32_t short_len = code & 0x3Fu;
    if (short_len == 0x3Fu) {
        if (!read_u32(out.length)) return false;
    } else {
        out.length = short_len;
    }
    return out.length <= remaining();
}

} // namespace opents4::gfx
