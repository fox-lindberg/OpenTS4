// src/gfx/abc_bootstrap.hpp
//
// Builds a minimal DoABC2 (SWF tag 82) bootstrap payload that installs safe
// fallback static delegates on EA's olympus.localization::LocKey and
// olympus.utils::TuningTagsUtils before SymbolClass constructs UI widgets.
// Without these delegates, widgets throw AVM2 TypeError #1006 in ConfigUI().

#pragma once

#include <cstdint>
#include <vector>

namespace opents4::gfx {

// Build the raw payload of a SWF DoABC2 (tag 82) tag with flags = 0 (eager init).
// Caller emits the returned bytes with tag ID 82 immediately after the movie's
// own DoABC2 tag and before SymbolClass / ShowFrame.
[[nodiscard]] std::vector<uint8_t> build_olympus_bootstrap_doabc2(
    bool install_lockey,
    bool install_tuning_tags
);

} // namespace opents4::gfx
