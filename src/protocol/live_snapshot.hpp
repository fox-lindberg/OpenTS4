// src/protocol/live_snapshot.hpp
//
// Lightweight tab-delimited live state snapshot format streamed over localhost
// TCP from opents4_pyboot (x86_64 Maxis Python server) to opents4_viewer
// (arm64 SDL3 rendering client). Zero external JSON dependencies.

#pragma once

#include <cstdint>
#include <cstdlib>
#include <sstream>
#include <string>
#include <vector>

namespace opents4::protocol {

struct LiveSimInfo {
    uint64_t id = 0;
    std::string first_name;
    std::string last_name;
    std::string age;
    int species = 1;
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    std::string aspiration;
    std::vector<uint64_t> casp_parts; // Real saved Everyday CASP part IDs
};

struct LiveObjectInfo {
    uint64_t id = 0;
    uint64_t guid = 0;
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float qx = 0.0f;
    float qy = 0.0f;
    float qz = 0.0f;
    float qw = 1.0f;
    int level = 0;
    float scale = 1.0f;
    uint32_t material_variant = 0;
    uint32_t geometry_state = 0;
};

struct LiveNotification {
    uint64_t id = 0;
    std::string title;
    std::string body;
};

struct LiveMotiveBar {
    uint64_t sim_id = 0;
    std::string name;
    float value = 50.0f; // [-100..100]
};

struct LiveSnapshot {
    std::string zone_state = "DISCONNECTED";
    uint64_t zone_id = 0;
    std::string household_name;
    uint32_t total_households = 0;
    uint32_t total_sim_infos = 0;
    uint64_t world_id = 0;
    uint64_t lot_id = 0;
    int clock_speed = 1;
    int64_t funds = 0;
    std::string clock_label = "Tue, 9:25 PM";
    std::vector<LiveSimInfo> active_sims;
    std::vector<LiveObjectInfo> lot_objects;
    std::vector<LiveMotiveBar> motives;
    std::vector<LiveNotification> notifications;
};

inline std::vector<std::string> split_tabs(const std::string& line) {
    std::vector<std::string> out;
    size_t start = 0;
    while (start <= line.size()) {
        const size_t pos = line.find('\t', start);
        if (pos == std::string::npos) {
            out.push_back(line.substr(start));
            break;
        }
        out.push_back(line.substr(start, pos - start));
        start = pos + 1;
    }
    return out;
}

// Incrementally feed one line from the TCP stream into `pending`.
// Returns true when an `END` marker completes a full snapshot frame.
inline bool apply_snapshot_line(const std::string& raw_line, LiveSnapshot& pending) {
    std::string line = raw_line;
    while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) {
        line.pop_back();
    }
    if (line.empty()) return false;

    if (line == "END") {
        return true;
    }

    const auto cols = split_tabs(line);
    if (cols.empty()) return false;

    if (cols[0] == "STATE" && cols.size() >= 9) {
        pending.active_sims.clear();
        pending.lot_objects.clear();
        pending.motives.clear();
        pending.notifications.clear();
        pending.zone_state = cols[1];
        pending.zone_id = std::strtoull(cols[2].c_str(), nullptr, 16);
        pending.household_name = cols[3];
        pending.total_households = static_cast<uint32_t>(std::strtoul(cols[4].c_str(), nullptr, 10));
        pending.total_sim_infos = static_cast<uint32_t>(std::strtoul(cols[5].c_str(), nullptr, 10));
        pending.world_id = std::strtoull(cols[6].c_str(), nullptr, 10);
        pending.lot_id = std::strtoull(cols[7].c_str(), nullptr, 10);
        pending.clock_speed = static_cast<int>(std::strtol(cols[8].c_str(), nullptr, 10));
    } else if (cols[0] == "FUNDS" && cols.size() >= 2) {
        pending.funds = static_cast<int64_t>(std::strtoll(cols[1].c_str(), nullptr, 10));
    } else if (cols[0] == "CLOCK" && cols.size() >= 2) {
        pending.clock_label = cols[1];
    } else if (cols[0] == "MOTIVE" && cols.size() >= 4) {
        LiveMotiveBar mb{};
        mb.sim_id = std::strtoull(cols[1].c_str(), nullptr, 10);
        mb.name = cols[2];
        mb.value = std::strtof(cols[3].c_str(), nullptr);
        pending.motives.push_back(std::move(mb));
    } else if (cols[0] == "NOTIFY" && cols.size() >= 4) {
        LiveNotification n{};
        n.id = std::strtoull(cols[1].c_str(), nullptr, 10);
        n.title = cols[2];
        n.body = cols[3];
        pending.notifications.push_back(std::move(n));
    } else if (cols[0] == "SIMPARTS" && cols.size() >= 3) {
        const uint64_t sid = std::strtoull(cols[1].c_str(), nullptr, 10);
        for (auto& sim : pending.active_sims) {
            if (sim.id != sid) continue;
            sim.casp_parts.clear();
            const std::string& csv = cols[2];
            size_t s = 0;
            while (s < csv.size()) {
                const size_t c = csv.find(',', s);
                const std::string tok = (c == std::string::npos) ? csv.substr(s) : csv.substr(s, c - s);
                if (!tok.empty()) {
                    sim.casp_parts.push_back(std::strtoull(tok.c_str(), nullptr, 16));
                }
                if (c == std::string::npos) break;
                s = c + 1;
            }
            break;
        }
    } else if (cols[0] == "SIM" && cols.size() >= 10) {
        LiveSimInfo sim{};
        sim.id = std::strtoull(cols[1].c_str(), nullptr, 10);
        sim.first_name = cols[2];
        sim.last_name = cols[3];
        sim.age = cols[4];
        sim.species = static_cast<int>(std::strtol(cols[5].c_str(), nullptr, 10));
        sim.x = std::strtof(cols[6].c_str(), nullptr);
        sim.y = std::strtof(cols[7].c_str(), nullptr);
        sim.z = std::strtof(cols[8].c_str(), nullptr);
        sim.aspiration = cols[9];
        pending.active_sims.push_back(std::move(sim));
    } else if (cols[0] == "OBJ" && cols.size() >= 8) {
        LiveObjectInfo obj{};
        obj.id = std::strtoull(cols[1].c_str(), nullptr, 10);
        obj.guid = std::strtoull(cols[2].c_str(), nullptr, 10);
        obj.x = std::strtof(cols[3].c_str(), nullptr);
        obj.y = std::strtof(cols[4].c_str(), nullptr);
        obj.z = std::strtof(cols[5].c_str(), nullptr);
        obj.level = static_cast<int>(std::strtol(cols[6].c_str(), nullptr, 10));
        obj.scale = std::strtof(cols[7].c_str(), nullptr);
        if (cols.size() >= 12) {
            obj.qx = std::strtof(cols[8].c_str(), nullptr);
            obj.qy = std::strtof(cols[9].c_str(), nullptr);
            obj.qz = std::strtof(cols[10].c_str(), nullptr);
            obj.qw = std::strtof(cols[11].c_str(), nullptr);
        }
        if (cols.size() >= 14) {
            obj.material_variant = static_cast<uint32_t>(std::strtoul(cols[12].c_str(), nullptr, 10));
            obj.geometry_state = static_cast<uint32_t>(std::strtoul(cols[13].c_str(), nullptr, 10));
        }
        pending.lot_objects.push_back(obj);
    }
    return false;
}

} // namespace opents4::protocol
