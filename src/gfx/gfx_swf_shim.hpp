// src/gfx/gfx_swf_shim.hpp
//
// Clean-room Scaleform .gfx -> standard SWF (FWS) shim and ExternalInterface
// ui.* command router preparing UI.package movies for Ruffle hosting.
//
// Handles the 4 Scaleform-only tags (research/scaleform_gfx_ui_1_130_87.md):
//   1000 ExporterInfo        -> stripped
//   1005 DefineCompactedFont -> rewritten to DefineFont3 (tag 75) stub
//   1008 DefineSubImage      -> recorded for DDS atlas cropping
//   1009 DefineExternalImage2-> recorded for DDS atlas resolution
// Routes the 12 core ui.* commands and safely no-ops the 11 QA/debug hooks.

#pragma once

#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

namespace opents4::gfx {

struct GfxShimStats {
    uint32_t exporter_info_stripped = 0;
    uint32_t compacted_fonts_rewritten = 0;
    uint32_t external_images_seen = 0;
    uint32_t sub_images_seen = 0;
    uint32_t tags_copied = 0;
};

// Rewrite an uncompressed Scaleform GFX movie into standard uncompressed SWF (FWS)
// bytes ready to be handed to a Ruffle AVM2 runtime once embedded.
[[nodiscard]] bool rewrite_gfx_to_swf(
    std::span<const uint8_t> gfx_bytes,
    std::vector<uint8_t>& swf_out,
    GfxShimStats& stats_out,
    std::string& error
);

// Dispatches ExternalInterface calls from UI.package AS3 bytecode to OpenTS4.
class ExternalInterfaceRouter {
public:
    using Handler = std::function<void(const std::string& args)>;

    ExternalInterfaceRouter();

    // Register a handler for one of the 12 core ui.* gameplay/UI commands.
    void register_command(const std::string& name, Handler handler);

    // Dispatch a command from AS3 ExternalInterface.call(name, args).
    // Returns true if handled or recognized as an intentional QA no-op hook.
    [[nodiscard]] bool dispatch(const std::string& name, const std::string& args) const;

    [[nodiscard]] static bool is_noop_hook(const std::string& name) noexcept;
    [[nodiscard]] static const std::vector<std::string>& core_command_names();

private:
    std::unordered_map<std::string, Handler> handlers_;
};

} // namespace opents4::gfx
