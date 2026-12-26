// src/sim/clock.hpp
//
// Simulation clock mirroring The Sims 4's ServerClock (clock_service).
// Manages pause/1x/2x/3x speed multipliers and accumulates scaled simulation ticks.

#pragma once

#include <cstdint>

namespace opents4::sim {

enum class ClockSpeed : int {
    Paused = 0,
    Normal = 1,
    Fast   = 2,
    Ultra  = 3,
};

class ServerClock {
public:
    ServerClock() = default;

    void set_speed(ClockSpeed speed) noexcept { speed_ = speed; }
    [[nodiscard]] ClockSpeed speed() const noexcept { return speed_; }
    [[nodiscard]] bool is_paused() const noexcept { return speed_ == ClockSpeed::Paused; }

    // Return the active time multiplier (0, 1, 2, or 4).
    [[nodiscard]] float multiplier() const noexcept;

    // Advance clock by `real_dt_seconds`; returns the scaled simulation dt.
    float advance(float real_dt_seconds) noexcept;

    [[nodiscard]] double sim_seconds() const noexcept { return sim_seconds_; }
    [[nodiscard]] uint64_t tick_count() const noexcept { return tick_count_; }

private:
    ClockSpeed speed_ = ClockSpeed::Normal;
    double sim_seconds_ = 0.0;
    uint64_t tick_count_ = 0;
};

} // namespace opents4::sim
