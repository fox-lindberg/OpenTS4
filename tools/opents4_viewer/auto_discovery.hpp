// tools/opents4_viewer/auto_discovery.hpp
//
// Zero-CLI runtime discovery for user-owned macOS The Sims 4 install paths,
// DLC packs directory, and local Slot_*.save files. Supports simple env
// overrides (OPENTS4_APP_DIR, OPENTS4_PACKS_DIR, OPENTS4_SAVES_DIR) only when
// the default locations are absent or overridden.

#pragma once

#include "game_state.hpp"

#include <string>
#include <vector>

namespace opents4::viewer {

struct DiscoveredPaths {
    std::string app_dir;
    std::string packs_dir;
    std::string saves_dir;
    std::vector<DiscoveredSave> saves;
};

// Locate installed TS4 paths and enumerate valid Slot_*.save files on disk.
[[nodiscard]] DiscoveredPaths discover_ts4_paths();

} // namespace opents4::viewer
