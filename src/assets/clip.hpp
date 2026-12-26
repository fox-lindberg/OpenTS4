// src/assets/clip.hpp
//
// Clean-room parser for Sims 4 CLIP (0x6B20C4F3) animation clip containers.
// Extracts duration, frame count, codec metadata, and source track names
// to pair with DecodedRig and DecodedGeom for Sim animations (Milestone P3).

#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace opents4::assets {

constexpr uint32_t kResourceTypeClip = 0x6B20C4F3u;

struct ClipHeader {
    uint32_t format_tag = 0;
    uint32_t version = 0;
    float duration_seconds = 0.0f;
    uint32_t tick_count = 0;
    uint32_t channel_count = 0;
    std::string clip_name;
    std::vector<std::string> rig_names;
};

// Inspect a binary CLIP / _S3_CLIP payload (safe bounds-checked reader).
[[nodiscard]] bool decode_clip_header(
    std::span<const uint8_t> data,
    ClipHeader& out,
    std::string& error
);

} // namespace opents4::assets
