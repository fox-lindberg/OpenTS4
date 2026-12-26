// tests/test_m5.cpp
//
// Unit tests for Milestone 5: math/geometry, bilinear terrain sampling,
// footprint placement, line-of-sight blocking, A* routing, and Zone lifecycle.

#include "core/math.hpp"
#include "world/zone.hpp"

#include <cmath>
#include <iostream>

int run_m5_tests() {
    int failures = 0;

    // 1. Math & geometry checks.
    const opents4::core::Vec2 a{0.0f, 0.0f};
    const opents4::core::Vec2 b{3.0f, 4.0f};
    if (std::fabs(opents4::core::distance(a, b) - 5.0f) > 1e-4f) {
        std::cerr << "[FAIL] Vec2 distance expected 5.0\n";
        ++failures;
    }
    const opents4::core::Rect2D r1{0.0f, 0.0f, 2.0f, 2.0f};
    const opents4::core::Rect2D r2{2.0f, 0.0f, 4.0f, 2.0f}; // touching edge only
    const opents4::core::Rect2D r3{1.0f, 1.0f, 3.0f, 3.0f}; // overlaps
    if (r1.overlaps(r2) || !r1.overlaps(r3)) {
        std::cerr << "[FAIL] Rect2D overlap semantics mismatch\n";
        ++failures;
    }

    // 2. Zone + Terrain bilinear sampling.
    opents4::world::Zone zone(561003498907505871ULL, 2896445168ULL, 10, 10);
    zone.terrain().set_height(0, 0, 0.0f);
    zone.terrain().set_height(1, 0, 2.0f);
    zone.terrain().set_height(0, 1, 2.0f);
    zone.terrain().set_height(1, 1, 4.0f);
    const float mid = zone.terrain().sample_height(0.5f, 0.5f);
    if (std::fabs(mid - 2.0f) > 1e-4f) {
        std::cerr << "[FAIL] bilinear terrain mid height expected 2.0, got " << mid << '\n';
        ++failures;
    }

    // 3. Footprint placement & collision.
    opents4::world::Footprint wall{100, {4.0f, 0.0f, 5.0f, 7.0f}, true, true};
    opents4::world::Footprint overlapping{101, {4.5f, 2.0f, 6.0f, 3.0f}, true, true};
    opents4::world::Footprint clear_obj{102, {7.0f, 2.0f, 8.0f, 3.0f}, true, true};

    if (!zone.place_object(wall) || zone.place_object(overlapping) || !zone.place_object(clear_obj)) {
        std::cerr << "[FAIL] Zone footprint placement collision mismatch\n";
        ++failures;
    }
    if (zone.object_count() != 2) {
        std::cerr << "[FAIL] Zone object_count expected 2\n";
        ++failures;
    }

    // 4. Line-of-sight blocked by wall, clear around end of wall.
    if (zone.spatial().has_line_of_sight({2.0f, 2.0f}, {6.0f, 2.0f})) {
        std::cerr << "[FAIL] LOS should be blocked by wall\n";
        ++failures;
    }
    if (!zone.spatial().has_line_of_sight({2.0f, 8.5f}, {6.0f, 8.5f})) {
        std::cerr << "[FAIL] LOS should be clear past wall\n";
        ++failures;
    }

    // 5. A* path must route around the wall (z >= 7) without passing through x=4, z<7.
    const auto path = opents4::world::find_path(zone.spatial(), {2, 2}, {6, 2});
    if (path.empty() || path.front() != opents4::world::GridCell{2, 2} ||
        path.back() != opents4::world::GridCell{6, 2}) {
        std::cerr << "[FAIL] A* failed to find path around wall\n";
        ++failures;
    }
    for (const auto& cell : path) {
        if (zone.spatial().is_cell_blocked(cell.x, cell.z)) {
            std::cerr << "[FAIL] A* path stepped through blocked cell\n";
            ++failures;
        }
    }

    // 6. Sim membership.
    zone.add_sim(42);
    if (!zone.has_sim(42) || zone.sim_count() != 1 || !zone.remove_sim(42) || zone.has_sim(42)) {
        std::cerr << "[FAIL] Zone sim membership mismatch\n";
        ++failures;
    }

    return failures;
}
