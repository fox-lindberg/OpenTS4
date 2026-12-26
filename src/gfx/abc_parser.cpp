// src/gfx/abc_parser.cpp
//
// Implementation of the clean-room AVM2 DoABC2 constant pool parser.

#include "gfx/abc_parser.hpp"

#include <cstring>

namespace opents4::gfx {

namespace {

class AbcReader {
public:
    explicit AbcReader(std::span<const uint8_t> d) noexcept : data_(d) {}

    bool read_u8(uint8_t& out) noexcept {
        if (pos_ >= data_.size()) return false;
        out = data_[pos_++];
        return true;
    }

    bool read_u16(uint16_t& out) noexcept {
        if (pos_ + 2 > data_.size()) return false;
        out = static_cast<uint16_t>(data_[pos_])
            | (static_cast<uint16_t>(data_[pos_ + 1]) << 8);
        pos_ += 2;
        return true;
    }

    bool read_u30(uint32_t& out) noexcept {
        out = 0;
        for (int i = 0; i < 5; ++i) {
            uint8_t b = 0;
            if (!read_u8(b)) return false;
            out |= static_cast<uint32_t>(b & 0x7Fu) << (i * 7);
            if ((b & 0x80u) == 0) return true;
        }
        return false;
    }

    bool read_s32(int32_t& out) noexcept {
        uint32_t u = 0;
        if (!read_u30(u)) return false;
        out = static_cast<int32_t>(u);
        return true;
    }

    bool read_d64(double& out) noexcept {
        if (pos_ + 8 > data_.size()) return false;
        std::memcpy(&out, data_.data() + pos_, sizeof(out));
        pos_ += 8;
        return true;
    }

    bool read_str(std::string& out) {
        uint32_t len = 0;
        if (!read_u30(len) || pos_ + len > data_.size()) return false;
        out.assign(reinterpret_cast<const char*>(data_.data() + pos_), len);
        pos_ += len;
        return true;
    }

private:
    std::span<const uint8_t> data_;
    size_t pos_ = 0;
};

} // namespace

bool parse_abc_header(
    std::span<const uint8_t> data,
    AbcFile& out,
    std::string& error
) {
    out = {};
    AbcReader r(data);
    if (!r.read_u16(out.minor_version) || !r.read_u16(out.major_version)) {
        error = "ABC header truncated";
        return false;
    }
    if (out.major_version < 40 || out.major_version > 50) {
        error = "Unexpected AVM2 major version";
        return false;
    }

    uint32_t int_count = 0;
    if (!r.read_u30(int_count) || int_count > 1000000) { error = "ABC int_count invalid"; return false; }
    out.ints.reserve(int_count ? int_count : 1);
    out.ints.push_back(0);
    for (uint32_t i = 1; i < int_count; ++i) {
        int32_t v = 0;
        if (!r.read_s32(v)) { error = "ABC int truncated"; return false; }
        out.ints.push_back(v);
    }

    uint32_t uint_count = 0;
    if (!r.read_u30(uint_count) || uint_count > 1000000) { error = "ABC uint_count invalid"; return false; }
    out.uints.reserve(uint_count ? uint_count : 1);
    out.uints.push_back(0);
    for (uint32_t i = 1; i < uint_count; ++i) {
        uint32_t v = 0;
        if (!r.read_u30(v)) { error = "ABC uint truncated"; return false; }
        out.uints.push_back(v);
    }

    uint32_t double_count = 0;
    if (!r.read_u30(double_count) || double_count > 1000000) { error = "ABC double_count invalid"; return false; }
    out.doubles.reserve(double_count ? double_count : 1);
    out.doubles.push_back(0.0);
    for (uint32_t i = 1; i < double_count; ++i) {
        double d = 0.0;
        if (!r.read_d64(d)) { error = "ABC double truncated"; return false; }
        out.doubles.push_back(d);
    }

    uint32_t str_count = 0;
    if (!r.read_u30(str_count) || str_count > 2000000) { error = "ABC string_count invalid"; return false; }
    out.strings.reserve(str_count ? str_count : 1);
    out.strings.emplace_back("");
    for (uint32_t i = 1; i < str_count; ++i) {
        std::string s;
        if (!r.read_str(s)) { error = "ABC string truncated"; return false; }
        out.strings.push_back(std::move(s));
    }

    // Namespaces (kind u8 + name string index u30).
    if (!r.read_u30(out.namespace_count) || out.namespace_count > 1000000) {
        error = "ABC namespace_count invalid"; return false;
    }
    out.namespaces.reserve(out.namespace_count ? out.namespace_count : 1);
    out.namespaces.emplace_back("");
    for (uint32_t i = 1; i < out.namespace_count; ++i) {
        uint8_t kind = 0;
        uint32_t name_idx = 0;
        if (!r.read_u8(kind) || !r.read_u30(name_idx)) { error = "ABC namespace truncated"; return false; }
        out.namespaces.push_back(name_idx < out.strings.size() ? out.strings[name_idx] : "");
    }

    // Namespace sets (count u30 + count * ns_idx u30).
    if (!r.read_u30(out.ns_set_count) || out.ns_set_count > 1000000) {
        error = "ABC ns_set_count invalid"; return false;
    }
    for (uint32_t i = 1; i < out.ns_set_count; ++i) {
        uint32_t cnt = 0;
        if (!r.read_u30(cnt) || cnt > 65536) { error = "ABC ns_set len invalid"; return false; }
        for (uint32_t j = 0; j < cnt; ++j) {
            uint32_t idx = 0;
            if (!r.read_u30(idx)) { error = "ABC ns_set entry truncated"; return false; }
        }
    }

    // Multinames (kind u8 + payload by AVM2 kind).
    if (!r.read_u30(out.multiname_count) || out.multiname_count > 2000000) {
        error = "ABC multiname_count invalid"; return false;
    }
    out.multinames.reserve(out.multiname_count ? out.multiname_count : 1);
    out.multinames.emplace_back("");
    for (uint32_t i = 1; i < out.multiname_count; ++i) {
        uint8_t kind = 0;
        if (!r.read_u8(kind)) { error = "ABC multiname kind truncated"; return false; }
        std::string label;
        switch (kind) {
            case 0x07: case 0x0D: { // QName / QNameA
                uint32_t ns = 0, nm = 0;
                if (!r.read_u30(ns) || !r.read_u30(nm)) { error = "ABC QName truncated"; return false; }
                if (nm < out.strings.size()) label = out.strings[nm];
                break;
            }
            case 0x0F: case 0x10: { // RTQName / RTQNameA
                uint32_t nm = 0;
                if (!r.read_u30(nm)) { error = "ABC RTQName truncated"; return false; }
                if (nm < out.strings.size()) label = out.strings[nm];
                break;
            }
            case 0x11: case 0x12: // RTQNameL / RTQNameLA
                break;
            case 0x09: case 0x0E: { // Multiname / MultinameA
                uint32_t nm = 0, nss = 0;
                if (!r.read_u30(nm) || !r.read_u30(nss)) { error = "ABC Multiname truncated"; return false; }
                if (nm < out.strings.size()) label = out.strings[nm];
                break;
            }
            case 0x1B: case 0x1C: { // MultinameL / MultinameLA
                uint32_t nss = 0;
                if (!r.read_u30(nss)) { error = "ABC MultinameL truncated"; return false; }
                break;
            }
            case 0x1D: { // TypeName (generic)
                uint32_t base = 0, pcnt = 0;
                if (!r.read_u30(base) || !r.read_u30(pcnt) || pcnt > 16) { error = "ABC TypeName truncated"; return false; }
                for (uint32_t p = 0; p < pcnt; ++p) {
                    uint32_t pidx = 0;
                    if (!r.read_u30(pidx)) { error = "ABC TypeName param truncated"; return false; }
                }
                break;
            }
            default:
                error = "ABC unknown multiname kind";
                return false;
        }
        out.multinames.push_back(std::move(label));
    }

    (void)r.read_u30(out.method_count);
    return true;
}

} // namespace opents4::gfx
