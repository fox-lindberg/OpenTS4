// src/assets/mesh_rcol.cpp
//
// Implementation of the clean-room Sims 4 RCOL VRTF/VBUF/IBUF mesh decoder.

#include "assets/mesh_rcol.hpp"
#include "assets/rcol.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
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

inline float read_f32_le(const uint8_t* ptr) noexcept {
    const uint32_t bits = read_u32_le(ptr);
    float out = 0.0f;
    std::memcpy(&out, &bits, sizeof(out));
    return out;
}

} // namespace

bool decode_vrtf(
    std::span<const uint8_t> chunk,
    VertexFormat& out_fmt,
    std::string& error
) {
    out_fmt = {};
    out_fmt.pos_offset = -1;
    out_fmt.uv_offset = -1;

    if (chunk.size() < 16) {
        error = "VRTF chunk too small for header";
        return false;
    }
    if (chunk[0] != 'V' || chunk[1] != 'R' || chunk[2] != 'T' || chunk[3] != 'F') {
        error = "Invalid VRTF tag";
        return false;
    }

    const uint32_t stride = read_u32_le(chunk.data() + 8);
    const uint32_t elem_count = read_u32_le(chunk.data() + 12);
    if (stride == 0 || stride > 256 || elem_count > 64) {
        error = "VRTF stride or element count out of bounds";
        return false;
    }
    if (16 + static_cast<size_t>(elem_count) * 4 > chunk.size()) {
        error = "VRTF element list truncated";
        return false;
    }

    out_fmt.stride = stride;
    for (uint32_t i = 0; i < elem_count; ++i) {
        const uint8_t* ep = chunk.data() + 16 + i * 4;
        const uint8_t usage = ep[0];
        const uint8_t data_type = ep[2];
        const uint8_t offset = ep[3];
        if (offset >= stride) continue;

        // usage 0 = Position (skip dummy type=0 entries seen on some v2 VRTFs).
        if (usage == 0 && data_type != 0 && out_fmt.pos_offset < 0) {
            out_fmt.pos_offset = static_cast<int>(offset);
            out_fmt.pos_type = data_type;
        }
        // usage 2 = TexCoord0 (UV).
        if (usage == 2 && data_type != 0 && out_fmt.uv_offset < 0) {
            out_fmt.uv_offset = static_cast<int>(offset);
            out_fmt.uv_type = data_type;
        }
    }

    if (out_fmt.pos_offset < 0) {
        out_fmt.pos_offset = 0;
        // Single-element stride=12 VRTFs (e.g. [u=0,f=0,i=0,o=0]) store raw Float3 positions.
        out_fmt.pos_type = (stride == 12) ? 2 : 7;
    }
    return true;
}

bool decode_vbuf_with_format(
    std::span<const uint8_t> chunk,
    const VertexFormat& fmt,
    std::vector<core::Vec3>& out_positions,
    std::vector<core::Vec2>& out_uvs,
    std::string& error
) {
    out_positions.clear();
    out_uvs.clear();
    if (chunk.size() < 16) {
        error = "VBUF chunk too small for header";
        return false;
    }
    if (chunk[0] != 'V' || chunk[1] != 'B' || chunk[2] != 'U' || chunk[3] != 'F') {
        error = "Invalid VBUF tag";
        return false;
    }
    if (fmt.stride == 0 || fmt.pos_offset < 0) {
        error = "Invalid vertex format stride/offset";
        return false;
    }

    const size_t payload_bytes = chunk.size() - 16;
    if (payload_bytes == 0 || (payload_bytes % fmt.stride) != 0) {
        error = "VBUF payload size not divisible by vertex stride";
        return false;
    }

    const size_t vert_count = payload_bytes / fmt.stride;
    out_positions.reserve(vert_count);
    out_uvs.reserve(vert_count);

    for (size_t i = 0; i < vert_count; ++i) {
        const uint8_t* v = chunk.data() + 16 + i * fmt.stride;

        float x = 0.0f, y = 0.0f, z = 0.0f;
        const size_t po = static_cast<size_t>(fmt.pos_offset);
        if (fmt.pos_type == 2 && po + 12 <= fmt.stride) {
            // Float3 uncompressed position.
            x = read_f32_le(v + po + 0);
            y = read_f32_le(v + po + 4);
            z = read_f32_le(v + po + 8);
        } else if (po + 6 <= fmt.stride) {
            // Short4N signed 16-bit quantized position [-1, 1].
            x = static_cast<float>(read_i16_le(v + po + 0)) / 32767.0f;
            y = static_cast<float>(read_i16_le(v + po + 2)) / 32767.0f;
            z = static_cast<float>(read_i16_le(v + po + 4)) / 32767.0f;
        } else {
            error = "Position element exceeds vertex stride";
            return false;
        }
        out_positions.emplace_back(x, y, z);

        if (fmt.uv_offset >= 0) {
            const size_t uo = static_cast<size_t>(fmt.uv_offset);
            if (fmt.uv_type == 1 && uo + 8 <= fmt.stride) {
                out_uvs.emplace_back(read_f32_le(v + uo + 0), read_f32_le(v + uo + 4));
            } else if (uo + 4 <= fmt.stride) {
                // Short2N UV (Sims 4 typically packs UVs with 1/2048 or 1/32767 scale).
                const float u = static_cast<float>(read_i16_le(v + uo + 0)) / 32767.0f;
                const float vv = static_cast<float>(read_i16_le(v + uo + 2)) / 32767.0f;
                out_uvs.emplace_back(u, vv);
            } else {
                out_uvs.emplace_back(0.0f, 0.0f);
            }
        } else {
            out_uvs.emplace_back(0.0f, 0.0f);
        }
    }
    return true;
}

bool decode_vbuf_positions(
    std::span<const uint8_t> chunk,
    std::vector<core::Vec3>& out_positions,
    std::string& error
) {
    VertexFormat fmt{};
    fmt.stride = 8;
    fmt.pos_offset = 0;
    fmt.pos_type = 7;
    std::vector<core::Vec2> unused_uvs;
    return decode_vbuf_with_format(chunk, fmt, out_positions, unused_uvs, error);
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

bool decode_rcol_submeshes(
    std::span<const uint8_t> rcol_data,
    std::vector<DecodedMesh>& out_submeshes,
    std::string& error
) {
    out_submeshes.clear();
    RcolFile rcol;
    if (!rcol.parse(rcol_data, error)) {
        return false;
    }

    bool has_vrtf = false;
    VertexFormat cur_fmt{};
    const auto& chunks = rcol.chunks();

    // Helper: compute AABB and bounding sphere for a decoded mesh.
    auto compute_bounds = [](DecodedMesh& m) {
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
        for (const auto& p : m.positions) {
            mn.x = std::min(mn.x, p.x); mn.y = std::min(mn.y, p.y); mn.z = std::min(mn.z, p.z);
            mx.x = std::max(mx.x, p.x); mx.y = std::max(mx.y, p.y); mx.z = std::max(mx.z, p.z);
        }
        m.min_bounds = mn;
        m.max_bounds = mx;
        m.center = (mn + mx) * 0.5f;
        m.radius = std::max(0.05f, (mx - mn).length() * 0.5f);
    };

    for (size_t i = 0; i < chunks.size(); ++i) {
        const auto span = rcol_data.subspan(chunks[i].position, chunks[i].length);
        const std::string tag = chunks[i].tag_string();

        if (tag == "VRTF") {
            VertexFormat parsed{};
            std::string fe;
            if (decode_vrtf(span, parsed, fe)) {
                cur_fmt = parsed;
                has_vrtf = true;
            }
            continue;
        }

        if (tag != "VBUF") continue;
        if (i + 1 >= chunks.size() || chunks[i + 1].tag_string() != "IBUF") continue;
        const auto ib_span = rcol_data.subspan(chunks[i + 1].position, chunks[i + 1].length);

        // Skip tiny untyped dropshadow planes when a VRTF-backed mesh is present.
        if (!has_vrtf) continue;

        VertexFormat fmt = cur_fmt;
        std::vector<core::Vec3> positions;
        std::vector<core::Vec2> uvs;
        std::vector<uint32_t> indices;
        std::string ve, ie;
        if (!decode_vbuf_with_format(span, fmt, positions, uvs, ve) ||
            !decode_ibuf_indices(ib_span, indices, ie)) {
            continue;
        }

        const uint32_t vmax = static_cast<uint32_t>(positions.size());
        std::vector<uint32_t> valid_indices;
        valid_indices.reserve(indices.size());
        for (size_t k = 0; k + 2 < indices.size(); k += 3) {
            const uint32_t i0 = indices[k + 0];
            const uint32_t i1 = indices[k + 1];
            const uint32_t i2 = indices[k + 2];
            if (i0 < vmax && i1 < vmax && i2 < vmax) {
                valid_indices.push_back(i0);
                valid_indices.push_back(i1);
                valid_indices.push_back(i2);
            }
        }
        if (valid_indices.empty()) continue;

        // Pair with the nearest MATD chunk after IBUF (fallback: nearest before VBUF).
        int matd_idx = -1;
        for (size_t j = i + 2; j < chunks.size(); ++j) {
            const std::string jt = chunks[j].tag_string();
            if (jt == "VBUF" || jt == "VRTF") break;
            if (jt == "MATD" && chunks[j].length >= 44) {
                matd_idx = static_cast<int>(j);
                break;
            }
        }
        if (matd_idx < 0) {
            for (int j = static_cast<int>(i) - 1; j >= 0; --j) {
                const std::string jt = chunks[static_cast<size_t>(j)].tag_string();
                if (jt == "VBUF") break;
                if (jt == "MATD" && chunks[static_cast<size_t>(j)].length >= 44) {
                    matd_idx = j;
                    break;
                }
            }
        }

        DecodedMesh m{};
        m.positions = std::move(positions);
        m.uvs = std::move(uvs);
        m.indices = std::move(valid_indices);
        m.stride = fmt.stride;
        m.matd_chunk_index = matd_idx;
        compute_bounds(m);
        out_submeshes.push_back(std::move(m));
    }

    if (out_submeshes.empty()) {
        // Fallback to single legacy mesh decode (e.g. stride=8 MODLs with no VRTF).
        DecodedMesh fallback;
        if (decode_rcol_mesh(rcol_data, fallback, error)) {
            out_submeshes.push_back(std::move(fallback));
            return true;
        }
        error = "No decodable submeshes found in RCOL";
        return false;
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

    // Track the most recent VRTF so each VBUF uses its real interleaved stride.
    // Pick the candidate with the most valid triangles (skips dropshadow planes).
    bool has_vrtf = false;
    VertexFormat cur_fmt{};
    size_t best_score = 0;
    bool found_any = false;
    const auto& chunks = rcol.chunks();

    for (size_t i = 0; i < chunks.size(); ++i) {
        const auto span = rcol_data.subspan(chunks[i].position, chunks[i].length);
        const std::string tag = chunks[i].tag_string();

        if (tag == "VRTF") {
            VertexFormat parsed{};
            std::string fe;
            if (decode_vrtf(span, parsed, fe)) {
                cur_fmt = parsed;
                has_vrtf = true;
            }
            continue;
        }

        if (tag != "VBUF") continue;

        // Look ahead for the paired IBUF chunk right after this VBUF.
        if (i + 1 >= chunks.size() || chunks[i + 1].tag_string() != "IBUF") continue;
        const auto ib_span = rcol_data.subspan(chunks[i + 1].position, chunks[i + 1].length);

        VertexFormat fmt = has_vrtf ? cur_fmt : VertexFormat{8, 0, 7, -1, 0};
        std::vector<core::Vec3> positions;
        std::vector<core::Vec2> uvs;
        std::vector<uint32_t> indices;
        std::string ve, ie;
        if (!decode_vbuf_with_format(span, fmt, positions, uvs, ve) ||
            !decode_ibuf_indices(ib_span, indices, ie)) {
            continue;
        }

        // Validate triangle indices against vertex count.
        const uint32_t vmax = static_cast<uint32_t>(positions.size());
        std::vector<uint32_t> valid_indices;
        valid_indices.reserve(indices.size());
        for (size_t k = 0; k + 2 < indices.size(); k += 3) {
            const uint32_t i0 = indices[k + 0];
            const uint32_t i1 = indices[k + 1];
            const uint32_t i2 = indices[k + 2];
            if (i0 < vmax && i1 < vmax && i2 < vmax) {
                valid_indices.push_back(i0);
                valid_indices.push_back(i1);
                valid_indices.push_back(i2);
            }
        }
        if (valid_indices.empty()) continue;

        // Prefer real VRTF-backed meshes over untyped dropshadow quads.
        const size_t score = valid_indices.size() + (has_vrtf ? 1000000u : 0u);
        if (score > best_score) {
            best_score = score;
            out_mesh.positions = std::move(positions);
            out_mesh.uvs = std::move(uvs);
            out_mesh.indices = std::move(valid_indices);
            out_mesh.stride = fmt.stride;
            found_any = true;
        }
    }

    if (!found_any || out_mesh.positions.empty()) {
        error = "No decodable VRTF/VBUF/IBUF mesh pair found in RCOL";
        return false;
    }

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
