// src/protocol/interaction_menu.hpp
//
// Clean-room protocol structs and tab-delimited codecs for Milestone B7:
// Sim motives/needs bars and click-to-interact pie menu entries exchanged
// between opents4_pyboot and opents4_viewer.

#pragma once

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <sstream>
#include <string>
#include <vector>

namespace opents4::protocol {

struct SimMotive {
    uint64_t sim_id = 0;
    std::string name;      // e.g. "Hunger", "Energy", "Fun"
    float value = 0.0f;    // TS4 range: [-100.0, 100.0]
};

struct PieMenuItem {
    uint64_t interaction_id = 0;
    uint64_t target_object_id = 0;
    std::string label;     // e.g. "Sit", "Have a Quick Meal"
    std::string category;  // e.g. "Friendly", "Food", ""
    bool enabled = true;
};

struct InteractionState {
    std::vector<SimMotive> motives;
    std::vector<PieMenuItem> pie_menu;
    uint64_t active_target_id = 0;
};

// Normalize a TS4 motive value [-100..100] to a UI bar fill fraction [0..1].
inline float motive_fill_ratio(float value) noexcept {
    return std::clamp((value + 100.0f) * 0.005f, 0.0f, 1.0f);
}

// Parse a `MOTIVE\t<sim_id>\t<name>\t<value>` or `MENU\t<id>\t<target>\t<label>\t<cat>\t<0|1>` line.
inline bool apply_interaction_line(const std::string& raw_line, InteractionState& state) {
    std::string line = raw_line;
    while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) line.pop_back();
    if (line.empty()) return false;

    std::vector<std::string> cols;
    size_t start = 0;
    while (start <= line.size()) {
        const size_t pos = line.find('\t', start);
        if (pos == std::string::npos) {
            cols.push_back(line.substr(start));
            break;
        }
        cols.push_back(line.substr(start, pos - start));
        start = pos + 1;
    }
    if (cols.empty()) return false;

    if (cols[0] == "MOTIVE" && cols.size() >= 4) {
        SimMotive m{};
        m.sim_id = std::strtoull(cols[1].c_str(), nullptr, 10);
        m.name = cols[2];
        m.value = std::strtof(cols[3].c_str(), nullptr);
        state.motives.push_back(std::move(m));
        return true;
    }
    if (cols[0] == "MENU" && cols.size() >= 6) {
        PieMenuItem item{};
        item.interaction_id = std::strtoull(cols[1].c_str(), nullptr, 10);
        item.target_object_id = std::strtoull(cols[2].c_str(), nullptr, 10);
        item.label = cols[3];
        item.category = cols[4];
        item.enabled = (std::strtol(cols[5].c_str(), nullptr, 10) != 0);
        state.active_target_id = item.target_object_id;
        state.pie_menu.push_back(std::move(item));
        return true;
    }
    return false;
}

// Format a `RUN_INTERACTION` command to send back over TcpLineClient::send_line().
inline std::string format_run_interaction_cmd(uint64_t sim_id, uint64_t target_id, uint64_t interaction_id) {
    std::ostringstream oss;
    oss << "INTERACT\t" << sim_id << '\t' << target_id << '\t' << interaction_id;
    return oss.str();
}

} // namespace opents4::protocol
