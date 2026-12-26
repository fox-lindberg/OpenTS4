// src/assets/resourceman.cpp
//
// Implementation of the layered multi-archive TGI resource manager.
// Entries from higher-or-equal priority mounts replace earlier entries with
// the same TgiKey, matching Sims 4's FullBuild -> Delta -> Pack override rules.

#include "assets/resourceman.hpp"

#include <algorithm>

namespace opents4::assets {

bool ResourceManager::mount_package(
    const std::filesystem::path& path,
    int32_t priority,
    std::string& error
) {
    auto pkg = std::make_unique<DbpfPackage>();
    if (!pkg->open(path, error)) {
        return false;
    }

    const DbpfPackage* pkg_ptr = pkg.get();
    for (const auto& entry : pkg_ptr->entries()) {
        auto it = index_.find(entry.key);
        if (it == index_.end()) {
            index_.emplace(entry.key, ResolvedResource{pkg_ptr, &entry, priority});
        } else if (priority >= it->second.priority) {
            it->second = ResolvedResource{pkg_ptr, &entry, priority};
            ++override_count_;
        }
    }

    packages_.push_back(std::move(pkg));
    return true;
}

size_t ResourceManager::mount_directory(
    const std::filesystem::path& dir,
    int32_t priority,
    std::string& error
) {
    std::error_code ec;
    if (!std::filesystem::exists(dir, ec) || !std::filesystem::is_directory(dir, ec)) {
        error = "Directory does not exist: " + dir.string();
        return 0;
    }

    std::vector<std::filesystem::path> pkg_paths;
    for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
        if (entry.is_regular_file() && entry.path().extension() == ".package") {
            pkg_paths.push_back(entry.path());
        }
    }
    if (ec) {
        error = "Failed iterating directory '" + dir.string() + "': " + ec.message();
        return 0;
    }

    std::sort(pkg_paths.begin(), pkg_paths.end());

    size_t mounted = 0;
    for (const auto& p : pkg_paths) {
        std::string pkg_err;
        if (mount_package(p, priority, pkg_err)) {
            ++mounted;
        } else if (error.empty()) {
            error = pkg_err;
        }
    }
    return mounted;
}

const ResolvedResource* ResourceManager::find(const core::TgiKey& key) const noexcept {
    const auto it = index_.find(key);
    if (it == index_.end()) {
        return nullptr;
    }
    return &it->second;
}

bool ResourceManager::read(
    const core::TgiKey& key,
    std::vector<uint8_t>& out,
    std::string& error
) const {
    const ResolvedResource* resolved = find(key);
    if (!resolved || !resolved->package || !resolved->entry) {
        error = "Resource not found in mounted packages";
        return false;
    }
    return resolved->package->read_entry(*resolved->entry, out, error);
}

std::vector<core::TgiKey> ResourceManager::keys_of_type(uint32_t type_id) const {
    std::vector<core::TgiKey> out;
    for (const auto& [key, _] : index_) {
        if (key.type == type_id) {
            out.push_back(key);
        }
    }
    return out;
}

} // namespace opents4::assets
