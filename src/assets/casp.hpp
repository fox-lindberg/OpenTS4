// src/assets/casp.hpp
//
// Clean-room parser for Sims 4 CASP (0x034AEECB) Create-A-Sim Part resources.
// Extracts part version, name (UTF-16BE), body type, outfit/age/gender flags,
// and the trailing TGI table referencing GEOM (0x015A1849) meshes & DDS textures.

#pragma once

#include "core/hash.hpp"

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace opents4::assets {

constexpr uint32_t kResourceTypeCasp = 0x034AEECBu;

struct DecodedCasp {
    uint32_t version = 0;
    std::string part_name;
    uint32_t outfit_group = 0;
    uint32_t tgi_offset = 0;
    std::vector<core::TgiKey> tgi_table;
    std::vector<core::TgiKey> geom_refs; // Filtered 0x015A1849 entries
    std::vector<core::TgiKey> rle2_refs; // Filtered 0x3453CF95 diffuse texture entries
};

// Parse a binary CASP resource header, name, and trailing TGI table.
[[nodiscard]] bool decode_casp(
    std::span<const uint8_t> data,
    DecodedCasp& out,
    std::string& error
);

} // namespace opents4::assets
