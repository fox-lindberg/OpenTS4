// src/gfx/abc_parser.hpp
//
// Clean-room AVM2 (ActionScript 3 DoABC2) bytecode header and constant-pool
// parser for Scaleform GFx movies in The Sims 4 UI.package.

#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace opents4::gfx {

struct AbcFile {
    uint16_t minor_version = 0;
    uint16_t major_version = 0;
    std::vector<int32_t> ints;
    std::vector<uint32_t> uints;
    std::vector<double> doubles;
    std::vector<std::string> strings;
    uint32_t namespace_count = 0;
    uint32_t ns_set_count = 0;
    uint32_t multiname_count = 0;
    uint32_t method_count = 0;
    std::vector<std::string> namespaces;
    std::vector<std::string> multinames;
};

// Parse the version and constant pool (ints, uints, doubles, UTF-8 strings) of a DoABC2 block.
[[nodiscard]] bool parse_abc_header(
    std::span<const uint8_t> data,
    AbcFile& out,
    std::string& error
);

} // namespace opents4::gfx
