// tools/opents4_viewer/auto_discovery.cpp
//
// Implementation of zero-CLI TS4 install and save discovery on macOS.

#include "auto_discovery.hpp"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <sstream>

namespace opents4::viewer {

namespace {

namespace fs = std::filesystem;

std::string get_env_str(const char* name) {
    const char* v = std::getenv(name);
    return (v && *v) ? std::string(v) : std::string{};
}

std::string format_size_mb(uint64_t bytes) {
    const double mb = static_cast<double>(bytes) / (1024.0 * 1024.0);
    std::ostringstream oss;
    oss.precision(mb >= 10.0 ? 0 : 1);
    oss << std::fixed << mb << " MB";
    return oss.str();
}

} // namespace

DiscoveredPaths discover_ts4_paths() {
    DiscoveredPaths out{};
    std::error_code ec;

    // 1. App bundle Contents directory.
    if (const std::string env_app = get_env_str("OPENTS4_APP_DIR"); !env_app.empty()) {
        out.app_dir = env_app;
    } else {
        const fs::path default_app = "/Applications/EA Games/The Sims 4.app/Contents";
        if (fs::is_directory(default_app, ec)) {
            out.app_dir = default_app.string();
        }
    }

    // 2. Optional DLC packs directory.
    if (const std::string env_packs = get_env_str("OPENTS4_PACKS_DIR"); !env_packs.empty()) {
        out.packs_dir = env_packs;
    } else {
        const fs::path default_packs = "/Applications/EA Games/The Sims 4 Packs";
        if (fs::is_directory(default_packs, ec)) {
            out.packs_dir = default_packs.string();
        }
    }

    // 3. User saves directory (~/Documents/Electronic Arts/The Sims 4/saves).
    if (const std::string env_saves = get_env_str("OPENTS4_SAVES_DIR"); !env_saves.empty()) {
        out.saves_dir = env_saves;
    } else if (const std::string home = get_env_str("HOME"); !home.empty()) {
        const fs::path default_saves = fs::path(home) / "Documents" / "Electronic Arts" / "The Sims 4" / "saves";
        if (fs::is_directory(default_saves, ec)) {
            out.saves_dir = default_saves.string();
        }
    }

    // 4. Enumerate Slot_*.save files (exclude .ver0..ver4 backups).
    if (!out.saves_dir.empty() && fs::is_directory(out.saves_dir, ec)) {
        for (const auto& entry : fs::directory_iterator(out.saves_dir, ec)) {
            if (!entry.is_regular_file(ec)) continue;
            const std::string fn = entry.path().filename().string();
            if (fn.rfind("Slot_", 0) != 0) continue;
            if (entry.path().extension() != ".save") continue;

            DiscoveredSave s{};
            s.path = entry.path().string();
            s.filename = fn;
            s.size_bytes = static_cast<uint64_t>(entry.file_size(ec));
            s.label = fn + " (" + format_size_mb(s.size_bytes) + ")";
            out.saves.push_back(std::move(s));
        }
        std::sort(out.saves.begin(), out.saves.end(), [](const DiscoveredSave& a, const DiscoveredSave& b) {
            return a.size_bytes > b.size_bytes;
        });
    }

    return out;
}

} // namespace opents4::viewer
