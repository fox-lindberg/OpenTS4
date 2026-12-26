// src/assets/resourceman.hpp
//
// Layered multi-archive TGI resource manager mirroring _resourceman.
// Higher-priority mounts override lower-priority entries sharing the same
// TgiKey (e.g., FullBuild=100 < Delta=200 < Packs=300 < Mods=500).

#pragma once

#include "assets/dbpf.hpp"
#include "core/hash.hpp"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace opents4::assets {

// Reference to the winning entry for a given TGI key across all mounted packages.
struct ResolvedResource {
    const DbpfPackage* package = nullptr;
    const DbpfEntry* entry = nullptr;
    int32_t priority = 0;
};

class ResourceManager {
public:
    ResourceManager() = default;

    // Mount a single DBPF 2.1 .package file at the given override priority.
    [[nodiscard]] bool mount_package(
        const std::filesystem::path& path,
        int32_t priority,
        std::string& error
    );

    // Mount all *.package files directly inside `dir` in deterministic filename order.
    // Returns the number of packages successfully mounted.
    [[nodiscard]] size_t mount_directory(
        const std::filesystem::path& dir,
        int32_t priority,
        std::string& error
    );

    // Resolve the highest-priority entry matching `key` (returns nullptr if missing).
    [[nodiscard]] const ResolvedResource* find(const core::TgiKey& key) const noexcept;

    // Read and decompress the winning resource for `key`.
    [[nodiscard]] bool read(
        const core::TgiKey& key,
        std::vector<uint8_t>& out,
        std::string& error
    ) const;

    // List all unique resolved TGI keys matching `type_id`.
    [[nodiscard]] std::vector<core::TgiKey> keys_of_type(uint32_t type_id) const;

    [[nodiscard]] size_t package_count() const noexcept { return packages_.size(); }
    [[nodiscard]] size_t unique_resource_count() const noexcept { return index_.size(); }
    [[nodiscard]] size_t override_count() const noexcept { return override_count_; }

private:
    std::vector<std::unique_ptr<DbpfPackage>> packages_;
    std::unordered_map<core::TgiKey, ResolvedResource, core::TgiKeyHash> index_;
    size_t override_count_ = 0;
};

} // namespace opents4::assets
