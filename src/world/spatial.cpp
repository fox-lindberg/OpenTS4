// src/world/spatial.cpp
//
// Implementation of SpatialIndex (footprints, placement, line-of-sight) and
// 8-directional A* pathfinding over tile grids.

#include "world/spatial.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <queue>
#include <unordered_set>

namespace opents4::world {

namespace {

struct CellHash {
    size_t operator()(const GridCell& c) const noexcept {
        return (static_cast<size_t>(static_cast<uint32_t>(c.x)) << 32)
             ^ static_cast<size_t>(static_cast<uint32_t>(c.z));
    }
};

struct OpenNode {
    GridCell cell;
    float f_score = 0.0f;
    bool operator>(const OpenNode& o) const noexcept { return f_score > o.f_score; }
};

inline float octile_heuristic(GridCell a, GridCell b) noexcept {
    const float dx = static_cast<float>(std::abs(a.x - b.x));
    const float dz = static_cast<float>(std::abs(a.z - b.z));
    const float mn = std::min(dx, dz);
    const float mx = std::max(dx, dz);
    return (mx - mn) + mn * 1.41421356f;
}

} // namespace

SpatialIndex::SpatialIndex(int32_t width_tiles, int32_t depth_tiles)
    : width_(width_tiles > 0 ? width_tiles : 0),
      depth_(depth_tiles > 0 ? depth_tiles : 0) {}

bool SpatialIndex::can_place(const Footprint& fp, uint64_t ignore_object_id) const noexcept {
    if (fp.rect.min_x < 0.0f || fp.rect.min_z < 0.0f ||
        fp.rect.max_x > static_cast<float>(width_) ||
        fp.rect.max_z > static_cast<float>(depth_)) {
        return false;
    }
    if (fp.rect.width() <= 0.0f || fp.rect.depth() <= 0.0f) {
        return false;
    }

    for (const auto& [id, existing] : footprints_) {
        if (id == ignore_object_id) {
            continue;
        }
        if (existing.rect.overlaps(fp.rect)) {
            return false;
        }
    }
    return true;
}

bool SpatialIndex::place(const Footprint& fp) {
    if (!can_place(fp, fp.object_id)) {
        return false;
    }
    footprints_[fp.object_id] = fp;
    return true;
}

bool SpatialIndex::remove(uint64_t object_id) {
    return footprints_.erase(object_id) > 0;
}

bool SpatialIndex::is_cell_blocked(int32_t x, int32_t z) const noexcept {
    if (x < 0 || z < 0 || x >= width_ || z >= depth_) {
        return true;
    }
    // Sample cell center against blocking footprints.
    const core::Vec2 center{static_cast<float>(x) + 0.5f, static_cast<float>(z) + 0.5f};
    for (const auto& [_, fp] : footprints_) {
        if (fp.blocks_routing && fp.rect.contains(center)) {
            return true;
        }
    }
    return false;
}

bool SpatialIndex::has_line_of_sight(const core::Vec2& from, const core::Vec2& to) const noexcept {
    const float dist = core::distance(from, to);
    if (dist <= 1e-4f) {
        return true;
    }
    // Step at quarter-tile resolution for reliable thin-wall detection.
    const int steps = std::max(1, static_cast<int>(std::ceil(dist * 4.0f)));
    for (int i = 1; i < steps; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(steps);
        const core::Vec2 p{
            from.x + (to.x - from.x) * t,
            from.z + (to.z - from.z) * t,
        };
        for (const auto& [_, fp] : footprints_) {
            if (fp.blocks_los && fp.rect.contains(p)) {
                return false;
            }
        }
    }
    return true;
}

std::vector<GridCell> find_path(const SpatialIndex& spatial, GridCell start, GridCell goal) {
    if (spatial.is_cell_blocked(start.x, start.z) || spatial.is_cell_blocked(goal.x, goal.z)) {
        return {};
    }
    if (start == goal) {
        return {start};
    }

    static constexpr int32_t kDirs[8][2] = {
        { 1,  0}, {-1,  0}, { 0,  1}, { 0, -1},
        { 1,  1}, { 1, -1}, {-1,  1}, {-1, -1},
    };

    std::priority_queue<OpenNode, std::vector<OpenNode>, std::greater<OpenNode>> open;
    std::unordered_map<GridCell, float, CellHash> g_score;
    std::unordered_map<GridCell, GridCell, CellHash> came_from;
    std::unordered_set<GridCell, CellHash> closed;

    g_score[start] = 0.0f;
    open.push(OpenNode{start, octile_heuristic(start, goal)});

    while (!open.empty()) {
        const GridCell cur = open.top().cell;
        open.pop();

        if (!closed.insert(cur).second) {
            continue;
        }
        if (cur == goal) {
            std::vector<GridCell> path;
            GridCell step = goal;
            path.push_back(step);
            while (step != start) {
                step = came_from[step];
                path.push_back(step);
            }
            std::reverse(path.begin(), path.end());
            return path;
        }

        const float cur_g = g_score[cur];
        for (const auto& d : kDirs) {
            const GridCell next{cur.x + d[0], cur.z + d[1]};
            if (spatial.is_cell_blocked(next.x, next.z) || closed.count(next)) {
                continue;
            }
            // Disallow diagonal corner cutting past adjacent blocked tiles.
            if (d[0] != 0 && d[1] != 0) {
                if (spatial.is_cell_blocked(cur.x + d[0], cur.z) ||
                    spatial.is_cell_blocked(cur.x, cur.z + d[1])) {
                    continue;
                }
            }

            const float step_cost = (d[0] != 0 && d[1] != 0) ? 1.41421356f : 1.0f;
            const float tentative_g = cur_g + step_cost;
            const auto it = g_score.find(next);
            if (it == g_score.end() || tentative_g < it->second) {
                came_from[next] = cur;
                g_score[next] = tentative_g;
                open.push(OpenNode{next, tentative_g + octile_heuristic(next, goal)});
            }
        }
    }

    return {};
}

} // namespace opents4::world
