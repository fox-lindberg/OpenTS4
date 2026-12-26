// src/assets/resource_cfg.hpp
//
// Parser for The Sims 4's Resource.cfg manifest used by Data/ and Mods/.
// Supports Priority <int> and PackedFile <pattern> rules so CC .package
// archives and overrides load in the same order as the retail game.

#pragma once

#include "assets/resourceman.hpp"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace opents4::assets {

// Single PackedFile rule bound to the active Priority when it was declared.
struct ResourceCfgRule {
    int32_t priority = 500;
    std::string pattern; // e.g. "*.package", "*/*.package"
};

class ResourceCfg {
public:
    ResourceCfg() = default;

    // Parse a Resource.cfg file from disk.
    [[nodiscard]] bool load(const std::filesystem::path& cfg_path, std::string& error);

    // Parse Resource.cfg rules directly from text (useful for unit tests).
    [[nodiscard]] bool parse(const std::string& text, std::string& error);

    [[nodiscard]] const std::vector<ResourceCfgRule>& rules() const noexcept { return rules_; }

    // Discover all .package files under `base_dir` matching the parsed rules,
    // returning (path, priority) pairs sorted deterministically per rule.
    [[nodiscard]] std::vector<std::pair<std::filesystem::path, int32_t>> resolve(
        const std::filesystem::path& base_dir
    ) const;

    // Convenience helper: resolve all matching packages and mount them into `mgr`.
    [[nodiscard]] size_t mount_into(
        const std::filesystem::path& base_dir,
        ResourceManager& mgr,
        std::string& error
    ) const;

private:
    std::vector<ResourceCfgRule> rules_;
};

} // namespace opents4::assets
