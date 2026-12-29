// tools/opents4_viewer/save_lot_loader.hpp
//
// Read-only loader that extracts both LDNB v3 lot architecture (walls, floors,
// elevations, pattern map) and ZoneObjectData placed objects directly from a
// user-owned Slot_*.save file. Allows launching straight into any discovered
// save from MainMenu with zero external server required.

#pragma once

#include "assets/architecture.hpp"
#include "protocol/live_snapshot.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace opents4::viewer {

struct LoadedSaveLot {
    bool ok = false;
    uint64_t zone_id = 0;
    uint8_t width = 0;
    uint8_t depth = 0;
    uint8_t num_levels = 0;
    size_t pattern_count = 0;
    size_t elev_valid = 0;
    size_t elev_nan = 0;
    size_t wall_tris = 0;
    size_t floor_tris = 0;
    uint32_t venue_id = 0; // Real venue type ID from LDNB v3 'venue' (0xe6bbd7de)
    int64_t funds = 0;     // Real household Simoleons from SaveGameData (0x0000000D)
    std::string household_name;
    float obj_min_x = 0.0f, obj_max_x = 0.0f;
    float obj_min_z = 0.0f, obj_max_z = 0.0f;
    float center_x = 0.0f;
    float center_z = 0.0f;
    assets::LotArchitecture architecture;
    std::vector<protocol::LiveObjectInfo> objects;
    std::string error;
};

// Load a lot from `save_path` (matching `target_zone_id` when non-zero, or
// choosing the richest walled/populated ZoneObjectData entry otherwise).
[[nodiscard]] LoadedSaveLot load_lot_from_save(
    const std::string& save_path,
    uint64_t target_zone_id = 0
);

} // namespace opents4::viewer
