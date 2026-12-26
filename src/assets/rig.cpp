// src/assets/rig.cpp
//
// Implementation of the clean-room Sims 4 RIG (0x8EAF13DE) v4 binary decoder.

#include "assets/rig.hpp"

#include <cstring>

namespace opents4::assets {

namespace {

class RigReader {
public:
    explicit RigReader(std::span<const uint8_t> d) : data_(d) {}

    bool read_u32(uint32_t& out) noexcept {
        if (pos_ + 4 > data_.size()) return false;
        out = static_cast<uint32_t>(data_[pos_])
            | (static_cast<uint32_t>(data_[pos_ + 1]) << 8)
            | (static_cast<uint32_t>(data_[pos_ + 2]) << 16)
            | (static_cast<uint32_t>(data_[pos_ + 3]) << 24);
        pos_ += 4;
        return true;
    }

    bool read_i32(int32_t& out) noexcept {
        uint32_t u = 0;
        if (!read_u32(u)) return false;
        out = static_cast<int32_t>(u);
        return true;
    }

    bool read_f32(float& out) noexcept {
        uint32_t u = 0;
        if (!read_u32(u)) return false;
        std::memcpy(&out, &u, sizeof(out));
        return true;
    }

    bool read_string(std::string& out) {
        uint32_t len = 0;
        if (!read_u32(len) || pos_ + len > data_.size()) return false;
        out.assign(reinterpret_cast<const char*>(data_.data() + pos_), len);
        pos_ += len;
        return true;
    }

private:
    std::span<const uint8_t> data_;
    size_t pos_ = 0;
};

} // namespace

bool decode_rig(
    std::span<const uint8_t> data,
    DecodedRig& out,
    std::string& error
) {
    out = {};
    RigReader r(data);
    if (!r.read_u32(out.major_version) || !r.read_u32(out.minor_version)) {
        error = "RIG payload truncated at header";
        return false;
    }

    uint32_t bone_count = 0;
    if (!r.read_u32(bone_count)) {
        error = "RIG payload truncated at bone count";
        return false;
    }
    if (bone_count > 10000) {
        error = "RIG bone count out of sane range";
        return false;
    }

    out.bones.reserve(bone_count);
    for (uint32_t i = 0; i < bone_count; ++i) {
        RigBone b{};
        bool ok =
            r.read_f32(b.pos[0]) && r.read_f32(b.pos[1]) && r.read_f32(b.pos[2]) &&
            r.read_f32(b.rot[0]) && r.read_f32(b.rot[1]) && r.read_f32(b.rot[2]) && r.read_f32(b.rot[3]) &&
            r.read_f32(b.scale[0]) && r.read_f32(b.scale[1]) && r.read_f32(b.scale[2]) &&
            r.read_string(b.name) &&
            r.read_i32(b.parent_index) &&
            r.read_u32(b.name_hash) &&
            r.read_u32(b.flags);
        if (!ok) {
            error = "RIG bone entry truncated at index " + std::to_string(i);
            return false;
        }
        out.bones.push_back(std::move(b));
    }

    // Major version >= 4 stores optional skeleton name after bones.
    if (out.major_version >= 4) {
        std::string sname;
        if (r.read_string(sname)) {
            out.skeleton_name = std::move(sname);
        }
    }
    return true;
}

} // namespace opents4::assets
