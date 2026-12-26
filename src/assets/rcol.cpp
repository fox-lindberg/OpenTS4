// src/assets/rcol.cpp
//
// Bounds-checked parser for Sims 4 RCOL headers and chunk index tables.
// Layout (little-endian):
//   0x00: version (u32, typically 3)
//   0x04: public_chunk_count (u32)
//   0x08: unused/reserved (u32)
//   0x0C: external_ref_count (u32)
//   0x10: internal_chunk_count (u32)
//   followed by internal_chunk_count TGI entries (ITG order: u64 inst, u32 type, u32 group),
//   external_ref_count TGI entries (ITG order),
//   and internal_chunk_count (offset u32, length u32) descriptors.

#include "assets/rcol.hpp"

namespace opents4::assets {

namespace {

inline uint32_t read_u32_le(const uint8_t* ptr) noexcept {
    return static_cast<uint32_t>(ptr[0])
         | (static_cast<uint32_t>(ptr[1]) << 8)
         | (static_cast<uint32_t>(ptr[2]) << 16)
         | (static_cast<uint32_t>(ptr[3]) << 24);
}

inline uint64_t read_u64_le(const uint8_t* ptr) noexcept {
    return static_cast<uint64_t>(read_u32_le(ptr))
         | (static_cast<uint64_t>(read_u32_le(ptr + 4)) << 32);
}

} // namespace

std::string RcolChunk::tag_string() const {
    std::string out;
    out.reserve(4);
    for (char c : tag) {
        out.push_back((c >= 0x20 && c <= 0x7E) ? c : '.');
    }
    return out;
}

bool RcolFile::parse(std::span<const uint8_t> data, std::string& error) {
    chunk_tgis_.clear();
    external_refs_.clear();
    chunks_.clear();

    if (data.size() < 20) {
        error = "RCOL payload too small for header";
        return false;
    }

    version_ = read_u32_le(data.data() + 0x00);
    public_chunk_count_ = read_u32_le(data.data() + 0x04);
    external_ref_count_ = read_u32_le(data.data() + 0x0C);
    const uint32_t internal_count = read_u32_le(data.data() + 0x10);

    if (internal_count > 100'000 || external_ref_count_ > 100'000) {
        error = "RCOL chunk/reference count out of sane bounds";
        return false;
    }

    size_t pos = 20;
    const size_t tgi_bytes = static_cast<size_t>(internal_count + external_ref_count_) * 16;
    const size_t desc_bytes = static_cast<size_t>(internal_count) * 8;
    if (pos + tgi_bytes + desc_bytes > data.size()) {
        error = "RCOL header tables exceed payload size";
        return false;
    }

    chunk_tgis_.reserve(internal_count);
    for (uint32_t i = 0; i < internal_count; ++i) {
        core::TgiKey key;
        key.instance = read_u64_le(data.data() + pos);
        key.type = read_u32_le(data.data() + pos + 8);
        key.group = read_u32_le(data.data() + pos + 12);
        chunk_tgis_.push_back(key);
        pos += 16;
    }

    // Preserve external reference TGI entries (e.g. DST/DDS textures referenced by MATD).
    external_refs_.reserve(external_ref_count_);
    for (uint32_t i = 0; i < external_ref_count_; ++i) {
        core::TgiKey key;
        key.instance = read_u64_le(data.data() + pos);
        key.type = read_u32_le(data.data() + pos + 8);
        key.group = read_u32_le(data.data() + pos + 12);
        external_refs_.push_back(key);
        pos += 16;
    }

    chunks_.reserve(internal_count);
    for (uint32_t i = 0; i < internal_count; ++i) {
        RcolChunk chunk;
        chunk.position = read_u32_le(data.data() + pos);
        chunk.length = read_u32_le(data.data() + pos + 4);
        pos += 8;

        if (static_cast<uint64_t>(chunk.position) + chunk.length > data.size()) {
            error = "RCOL chunk " + std::to_string(i) + " extends past payload end";
            return false;
        }
        if (chunk.length >= 4) {
            for (int j = 0; j < 4; ++j) {
                chunk.tag[j] = static_cast<char>(data[chunk.position + j]);
            }
        }
        if (chunk.length >= 8) {
            chunk.version = read_u32_le(data.data() + chunk.position + 4);
        }
        chunks_.push_back(chunk);
    }

    return true;
}

} // namespace opents4::assets
