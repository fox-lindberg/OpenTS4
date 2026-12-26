// src/sim/clock.cpp
//
// Implementation of ServerClock speed scaling.

#include "sim/clock.hpp"

#include <algorithm>

namespace opents4::sim {

float ServerClock::multiplier() const noexcept {
    switch (speed_) {
        case ClockSpeed::Paused: return 0.0f;
        case ClockSpeed::Normal: return 1.0f;
        case ClockSpeed::Fast:   return 2.0f;
        case ClockSpeed::Ultra:  return 4.0f;
    }
    return 1.0f;
}

float ServerClock::advance(float real_dt_seconds) noexcept {
    if (real_dt_seconds <= 0.0f) {
        return 0.0f;
    }
    const float clamped = std::min(real_dt_seconds, 0.25f);
    const float sim_dt = clamped * multiplier();
    if (sim_dt > 0.0f) {
        sim_seconds_ += static_cast<double>(sim_dt);
        ++tick_count_;
    }
    return sim_dt;
}

} // namespace opents4::sim
