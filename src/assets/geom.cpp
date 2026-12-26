// src/assets/geom.cpp
//
// Implementation of the clean-room Sims 4 CAS GEOM (0x015A1849) RCOL decoder.

#include "assets/geom.hpp"
#include "assets/rcol.hpp"

#include <cstring>

namespace opents4::assets {

namespace {

class GeomReader {
public:
    explicit GeomReader(std::span<const uint8_t> d) : data_(d) {}

    bool skip(size_t n) noexcept {
        if (pos_ + n > data_.size()) return false;
        pos_ += n;
        return true;
    }

    bool read_u8(uint8_t& out) noexcept {
        if (pos_ + 1 > data_.size()) return false;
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

    bool read_u32(uint32_t& out) noexcept {
        if (pos_ + 4 > data_.size()) return false;
        out = static_cast<uint32_t>(data_[pos_])
            | (static_cast<uint32_t>(data_[pos_ + 1]) << 8)
            | (static_cast<uint32_t>(data_[pos_ + 2]) << 16)
            | (static_cast<uint32_t>(data_[pos_ + 3]) << 24);
        pos_ += 4;
        return true;
    }

    bool read_f32(float& out) noexcept {
        uint32_t u = 0;
        if (!read_u32(u)) return false;
        std::memcpy(&out, &u, sizeof(out));
        return true;
    }

    [[nodiscard]] size_t tell() const noexcept { return pos_; }
    bool seek(size_t p) noexcept {
        if (p > data_.size()) return false;
        pos_ = p;
        return true;
    }

private:
    std::span<const uint8_t> data_;
    size_t pos_ = 0;
};

struct GeomVtxFormat {
    uint32_t usage = 0;
    uint32_t data_type = 0;
    uint8_t elem_size = 0;
};

} // namespace

bool decode_geom_chunk(
    std::span<const uint8_t> chunk,
    const std::vector<core::TgiKey>& external_refs,
    DecodedGeom& out,
    std::string& error
) {
    out = {};
    out.tgi_refs = external_refs;

    if (chunk.size() < 24 ||
        chunk[0] != 'G' || chunk[1] != 'E' || chunk[2] != 'O' || chunk[3] != 'M') {
        error = "Invalid GEOM chunk magic";
        return false;
    }

    GeomReader r(chunk);
    if (!r.skip(4) || !r.read_u32(out.version)) {
        error = "GEOM header truncated";
        return false;
    }

    // Offset & size of the TGI block relative to the position immediately after tgi_offset.
    uint32_t tgi_off = 0, tgi_size = 0;
    if (!r.read_u32(tgi_off) || !r.read_u32(tgi_size)) {
        error = "GEOM TGI table header truncated";
        return false;
    }

    uint32_t embedded_id = 0;
    if (!r.read_u32(embedded_id)) {
        error = "GEOM embedded id truncated";
        return false;
    }

    // Skip optional embedded MTNF block when present.
    if (embedded_id != 0) {
        uint32_t mtnf_size = 0;
        if (!r.read_u32(mtnf_size) || !r.skip(mtnf_size)) {
            error = "GEOM embedded MTNF truncated";
            return false;
        }
    }

    uint32_t merge_group = 0, sort_order = 0, num_verts = 0, num_fmts = 0;
    if (!r.read_u32(merge_group) || !r.read_u32(sort_order) ||
        !r.read_u32(num_verts) || !r.read_u32(num_fmts)) {
        error = "GEOM vertex header truncated";
        return false;
    }
    if (num_verts > 200000 || num_fmts > 32) {
        error = "GEOM vertex/format counts out of sane range";
        return false;
    }

    std::vector<GeomVtxFormat> fmts;
    fmts.reserve(num_fmts);
    for (uint32_t i = 0; i < num_fmts; ++i) {
        GeomVtxFormat f{};
        if (!r.read_u32(f.usage) || !r.read_u32(f.data_type) || !r.read_u8(f.elem_size)) {
            error = "GEOM vertex format entry truncated";
            return false;
        }
        fmts.push_back(f);
    }

    out.positions.resize(num_verts);
    out.normals.resize(num_verts, core::Vec3{0.0f, 1.0f, 0.0f});
    out.uvs.resize(num_verts, core::Vec2{0.0f, 0.0f});
    out.bones.resize(num_verts);

    for (uint32_t v = 0; v < num_verts; ++v) {
        for (const auto& f : fmts) {
            if (f.usage == 1 && f.elem_size >= 12) { // Position (Float3)
                float x = 0, y = 0, z = 0;
                if (!r.read_f32(x) || !r.read_f32(y) || !r.read_f32(z) || !r.skip(f.elem_size - 12)) {
                    error = "GEOM position truncated";
                    return false;
                }
                out.positions[v] = {x, y, z};
            } else if (f.usage == 2 && f.elem_size >= 12) { // Normal (Float3)
                float x = 0, y = 0, z = 0;
                if (!r.read_f32(x) || !r.read_f32(y) || !r.read_f32(z) || !r.skip(f.elem_size - 12)) {
                    error = "GEOM normal truncated";
                    return false;
                }
                out.normals[v] = {x, y, z};
            } else if (f.usage == 3 && f.elem_size >= 8) { // UV (Float2)
                float u = 0, tv = 0;
                if (!r.read_f32(u) || !r.read_f32(tv) || !r.skip(f.elem_size - 8)) {
                    error = "GEOM UV truncated";
                    return false;
                }
                out.uvs[v] = {u, tv};
            } else if (f.usage == 4 && f.elem_size >= 4) { // Bone assignment (UByte4)
                for (int b = 0; b < 4; ++b) {
                    if (!r.read_u8(out.bones[v].index[b])) {
                        error = "GEOM bone index truncated";
                        return false;
                    }
                }
                if (!r.skip(f.elem_size - 4)) return false;
            } else if (f.usage == 5 && f.elem_size >= 4) { // Bone weights (UByte4N)
                for (int b = 0; b < 4; ++b) {
                    if (!r.read_u8(out.bones[v].weight[b])) {
                        error = "GEOM bone weight truncated";
                        return false;
                    }
                }
                if (!r.skip(f.elem_size - 4)) return false;
            } else {
                if (!r.skip(f.elem_size)) {
                    error = "GEOM vertex attribute truncated";
                    return false;
                }
            }
        }
    }

    // Face index block: u32 num_face_point_lists (usually 1), u8 bytes_per_index (2 or 4), u32 num_face_points.
    uint32_t num_lists = 0;
    uint32_t num_pts = 0;
    uint8_t bpi = 0;
    if (!r.read_u32(num_lists) || num_lists == 0 || !r.read_u8(bpi) || !r.read_u32(num_pts)) {
        error = "GEOM face index header truncated";
        return false;
    }
    if (num_pts > 600000 || (bpi != 2 && bpi != 4)) {
        error = "GEOM face index format unsupported";
        return false;
    }
    out.indices.reserve(num_pts);
    for (uint32_t i = 0; i < num_pts; ++i) {
        if (bpi == 2) {
            uint16_t idx = 0;
            if (!r.read_u16(idx)) { error = "GEOM u16 index truncated"; return false; }
            out.indices.push_back(idx);
        } else {
            uint32_t idx = 0;
            if (!r.read_u32(idx)) { error = "GEOM u32 index truncated"; return false; }
            out.indices.push_back(idx);
        }
    }

    // Optional trailing skin bone hash table (safe to stop if EOF).
    uint32_t skin_idx = 0;
    uint32_t num_bones = 0;
    if (r.read_u32(skin_idx) && r.read_u32(num_bones) && num_bones <= 1024) {
        out.bone_hashes.reserve(num_bones);
        for (uint32_t i = 0; i < num_bones; ++i) {
            uint32_t h = 0;
            if (!r.read_u32(h)) break;
            out.bone_hashes.push_back(h);
        }
    }
    return true;
}

bool decode_rcol_geom(
    std::span<const uint8_t> rcol_data,
    DecodedGeom& out,
    std::string& error
) {
    RcolFile rcol;
    if (!rcol.parse(rcol_data, error)) {
        return false;
    }
    for (const auto& ch : rcol.chunks()) {
        if (ch.tag_string() == "GEOM" && ch.position + ch.length <= rcol_data.size()) {
            return decode_geom_chunk(
                rcol_data.subspan(ch.position, ch.length),
                rcol.external_refs(), out, error);
        }
    }
    error = "No GEOM chunk found in RCOL payload";
    return false;
}

} // namespace opents4::assets
