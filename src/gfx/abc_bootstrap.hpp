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

// Surgical in-place patch (same byte length, zero offset shifts) preventing
// UnfinishedBusinessAspirationUpdate.ParseObject() from calling back into
// GameplayStateData.GetAspirationObjectiveInfos() mid-GameplayStateData$cinit(),
// which throws AVM2 TypeError #1009 in Ruffle and leaves GameplayStateData null.
// Returns the number of call sites patched (0 or 1).
uint32_t patch_gameplay_state_cinit_guard(std::vector<uint8_t>& doabc2_payload);

// Surgical in-place patch (same byte length, zero offset shifts) in static
// CommunicationManager.AddMessageListener(): when a standalone movie has no
// WidgetManager shell, WidgetUtils.GetBaseName(widget) returns "UNKNOWN" and
// AddMessageListener silently drops every listener (including UpdateHouseholdMoney).
uint32_t patch_comm_mgr_unknown_widget_guard(std::vector<uint8_t>& doabc2_payload);

// Surgical in-place patch (same byte length, zero offset shifts) in static
// HighlightExtension.FindControllerHighlight(): returns null immediately so
// sealed Button subclasses missing console-only `mcControllerHighlight` never
// throw ReferenceError #1069 across siminfotray / siminfomotivepanel.
uint32_t patch_highlight_extension_guard(std::vector<uint8_t>& doabc2_payload);

// Surgical in-place patch (same byte length, zero offset shifts) in
// SimInfoMotivePanelContent.RestartCommodityContainers(): flips `fixed = true`
// to `fixed = false` so Ruffle's Vector.concat() never throws RangeError #1126.
uint32_t patch_motive_panel_fixed_vector_guard(std::vector<uint8_t>& doabc2_payload);

// Surgical in-place patch (same byte length, zero offset shifts) in
// RecoveryPanel.ConfigUI(): returns cleanly before accessing null mcHelpComponent.
uint32_t patch_recovery_panel_guard(std::vector<uint8_t>& doabc2_payload);

} // namespace opents4::gfx
