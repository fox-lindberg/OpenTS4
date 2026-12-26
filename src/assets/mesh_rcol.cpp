// src/assets/mesh_rcol.cpp
//
// Implementation of the clean-room Sims 4 RCOL VBUF/IBUF mesh decoder.

#include "assets/mesh_rcol.hpp"
#include "assets/rcol.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace opents4::assets {

namespace {

inline int16_t read_i16_le(const uint8_t* ptr) noexcept {
    const uint16_t u = static_cast<uint16_t>(ptr[0]) | (static_cast<uint16_t>(ptr[1]) << 8);
    return static_cast<int16_t>(u);
}

inline uint16_t read_u16_le(const uint8_t* ptr) noexcept {
    return static_cast<uint16_t>(ptr[0]) | (static_cast<uint16_t>(ptr[1]) << 8);
}

inline uint32_t read_u32_le(const uint8_t* ptr) noexcept {
    return static_cast<uint32_t>(ptr[0])
         | (static_cast<uint32_t>(ptr[1]) << 8)
         | (static_cast<uint32_t>(ptr[2]) << 16)
         | (static_cast<uint32_t>(ptr[3]) << 24);
}

} // namespace

bool decode_vbuf_positions(
    std::span<const uint8_t> chunk,
    std::vector<core::Vec3>& out_positions,
    std::string& error
) {
    out_positions.clear();
    if (chunk.size() < 16) {
        error = "VBUF chunk too small for header";
        return false;
    }
    if (chunk[0] != 'V' || chunk[1] != 'B' || chunk[2] != 'U' || chunk[3] != 'F') {
        error = "Invalid VBUF tag";
        return false;
    }
    const uint32_t payload_bytes = static_cast<uint32_t>(chunk.size() - 16);
    if (payload_bytes == 0 || (payload_bytes % 8) != 0) {
        error = "Unsupported VBUF vertex stride (expected 8-byte quantized i16x4)";
        return false;
    }

    const size_t vert_count = payload_bytes / 8;
    out_positions.reserve(vert_count);
    for (size_t i = 0; i < vert_count; ++i) {
        const uint8_t* v = chunk.data() + 16 + i * 8;
        // Sims 4 quantized positions are signed 16-bit normalized [-1, 1] scalars.
        const float x = static_cast<float>(read_i16_le(v + 0)) / 32767.0f;
        const float y = static_cast<float>(read_i16_le(v + 2)) / 32767.0f;
        const float z = static_cast<float>(read_i16_le(v + 4)) / 32767.0f;
        out_positions.emplace_back(x, y, z);
    }
    return true;
}

bool decode_ibuf_indices(
    std::span<const uint8_t> chunk,
    std::vector<uint32_t>& out_indices,
    std::string& error
) {
    out_indices.clear();
    if (chunk.size() < 16) {
        error = "IBUF chunk too small for header";
        return false;
    }
    if (chunk[0] != 'I' || chunk[1] != 'B' || chunk[2] != 'U' || chunk[3] != 'F') {
        error = "Invalid IBUF tag";
        return false;
    }

    const uint32_t flags = read_u32_le(chunk.data() + 8);
    const bool delta_encoded = (flags & 0x01u) != 0;
    const size_t count = (chunk.size() - 16) / 2;
    if (count < 3) {
        error = "IBUF contains fewer than 3 indices";
        return false;
    }

    out_indices.reserve(count);
    int32_t accum = 0;
    for (size_t i = 0; i < count; ++i) {
        const uint8_t* p = chunk.data() + 16 + i * 2;
        if (delta_encoded) {
            accum += static_cast<int32_t>(read_i16_le(p));
            if (accum < 0) {
                error = "IBUF delta index underflowed below 0";
                return false;
            }
            out_indices.push_back(static_cast<uint32_t>(accum));
        } else {
            out_indices.push_back(static_cast<uint32_t>(read_u16_le(p)));
        }
    }
    return true;
}

bool decode_rcol_mesh(
    std::span<const uint8_t> rcol_data,
    DecodedMesh& out_mesh,
    std::string& error
) {
    out_mesh = {};
    RcolFile rcol;
    if (!rcol.parse(rcol_data, error)) {
        return false;
    }

    bool got_vb = false;
    bool got_ib = false;
    for (const auto& chunk : rcol.chunks()) {
        const auto span = rcol_data.subspan(chunk.position, chunk.length);
        const std::string tag = chunk.tag_string();
        if (!got_vb && tag == "VBUF") {
            std::string ve;
            if (decode_vbuf_positions(span, out_mesh.positions, ve)) {
                got_vb = true;
            }
        } else if (!got_ib && tag == "IBUF") {
            std::string ie;
            if (decode_ibuf_indices(span, out_mesh.indices, ie)) {
                got_ib = true;
            }
        }
        if (got_vb && got_ib) {
            break;
        }
    }

    if (!got_vb || !got_ib || out_mesh.positions.empty()) {
        error = "No decodable VBUF/IBUF mesh pair found in RCOL";
        return false;
    }

    // Clamp/validate triangle indices against vertex count.
    const uint32_t vmax = static_cast<uint32_t>(out_mesh.positions.size());
    std::vector<uint32_t> valid_indices;
    valid_indices.reserve(out_mesh.indices.size());
    for (size_t i = 0; i + 2 < out_mesh.indices.size(); i += 3) {
        const uint32_t i0 = out_mesh.indices[i + 0];
        const uint32_t i1 = out_mesh.indices[i + 1];
        const uint32_t i2 = out_mesh.indices[i + 2];
        if (i0 < vmax && i1 < vmax && i2 < vmax) {
            valid_indices.push_back(i0);
            valid_indices.push_back(i1);
            valid_indices.push_back(i2);
        }
    }
    out_mesh.indices.swap(valid_indices);

    // Compute bounding box & sphere for camera framing.
    core::Vec3 mn{
        std::numeric_limits<float>::max(),
        std::numeric_limits<float>::max(),
        std::numeric_limits<float>::max(),
    };
    core::Vec3 mx{
        std::numeric_limits<float>::lowest(),
        std::numeric_limits<float>::lowest(),
        std::numeric_limits<float>::lowest(),
    };
    for (const auto& p : out_mesh.positions) {
        mn.x = std::min(mn.x, p.x); mn.y = std::min(mn.y, p.y); mn.z = std::min(mn.z, p.z);
        mx.x = std::max(mx.x, p.x); mx.y = std::max(mx.y, p.y); mx.z = std::max(mx.z, p.z);
    }
    out_mesh.min_bounds = mn;
    out_mesh.max_bounds = mx;
    out_mesh.center = (mn + mx) * 0.5f;
    out_mesh.radius = std::max(0.05f, (mx - mn).length() * 0.5f);
    return !out_mesh.indices.empty();
}

} // namespace opents4::assets
