// tests/test_m7.cpp
//
// Unit tests for Milestone 7: ServerClock speed multipliers and Distributor
// protobuf transform streaming over OmegaBus.

#include "protocol/omega_bus.hpp"
#include "protocol/proto_wire.hpp"
#include "sim/clock.hpp"
#include "sim/distributor.hpp"
#include "world/zone.hpp"

#include <cmath>
#include <cstring>
#include <iostream>

int run_m7_tests() {
    int failures = 0;

    // 1. ServerClock pause & speed scaling.
    opents4::sim::ServerClock clock;
    clock.set_speed(opents4::sim::ClockSpeed::Paused);
    if (clock.advance(0.1f) != 0.0f || clock.tick_count() != 0) {
        std::cerr << "[FAIL] paused ServerClock should not advance\n";
        ++failures;
    }
    clock.set_speed(opents4::sim::ClockSpeed::Ultra);
    const float dt = clock.advance(0.1f);
    if (std::fabs(dt - 0.4f) > 1e-4f || clock.tick_count() != 1) {
        std::cerr << "[FAIL] Ultra speed ServerClock expected 0.4s step\n";
        ++failures;
    }

    // 2. Distributor -> OmegaBus protobuf updates along an A* path around a wall.
    opents4::world::Zone zone(1, 1, 10, 10);
    zone.place_object({100, {4.0f, 0.0f, 0.0f, 6.0f}, true, true});

    opents4::protocol::OmegaBus omega;
    uint64_t decoded_id = 0;
    float decoded_x = 0.0f;
    size_t update_count = 0;

    omega.subscribe(opents4::sim::kMsgEntityTransformUpdate, [&](const opents4::protocol::OmegaMessage& msg) {
        ++update_count;
        opents4::protocol::ProtoReader reader(msg.payload);
        opents4::protocol::ProtoField f;
        std::string err;
        while (reader.read_next(f, err)) {
            if (f.field_number == 1) decoded_id = f.varint_value;
            else if (f.field_number == 2) std::memcpy(&decoded_x, &f.fixed32_value, sizeof(float));
        }
    });

    opents4::sim::Distributor dist(zone, omega);
    dist.spawn_sim(77, {1, 1});
    if (!dist.command_move_to(77, {7, 1})) {
        std::cerr << "[FAIL] Distributor failed to plan route around wall\n";
        return 1;
    }

    for (int i = 0; i < 100; ++i) {
        dist.tick(0.1f);
    }

    if (decoded_id != 77 || update_count < 2 || std::fabs(decoded_x - 7.5f) > 0.05f) {
        std::cerr << "[FAIL] Sim did not reach destination over OmegaBus (x="
                  << decoded_x << ", updates=" << update_count << ")\n";
        ++failures;
    }

    return failures;
}
