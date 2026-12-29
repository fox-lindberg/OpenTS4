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

#include "gfx/compacted_font.hpp"

#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

namespace opents4::gfx {

struct GfxShimStats {
    uint32_t exporter_info_stripped = 0;
    uint32_t background_stripped = 0;
    uint32_t imports_stripped = 0;
    uint32_t compacted_fonts_rewritten = 0;
    uint32_t external_images_seen = 0;
    uint32_t external_images_resolved = 0;
    uint32_t sub_images_seen = 0;
    uint32_t sub_images_emitted = 0;
    uint32_t tags_copied = 0;
};

// Optional callback that resolves a DefineExternalImage2 filename (e.g. "pressstart_I1.dds")
// into tightly-packed RGBA8 pixels matching (expected_w x expected_h).
using DdsAtlasResolver = std::function<bool(
    const std::string& filename,
    uint16_t expected_w,
    uint16_t expected_h,
    std::vector<uint8_t>& rgba_out,
    uint32_t& out_w,
    uint32_t& out_h
)>;

// Rewrite an uncompressed Scaleform GFX movie into standard uncompressed SWF (FWS)
// bytes ready to be handed to a Ruffle AVM2 runtime. When `resolver` is provided,
// DefineExternalImage2 (1009) + DefineSubImage (1008) tags are cropped and emitted
// as standard SWF DefineBitsLossless2 (tag 36) bitmaps. When `shared_fonts` is
// non-empty, each font is injected as a DefineFont3 (tag 75) stub before frame 1.
[[nodiscard]] bool rewrite_gfx_to_swf(
    std::span<const uint8_t> gfx_bytes,
    std::vector<uint8_t>& swf_out,
    GfxShimStats& stats_out,
    std::string& error,
    const DdsAtlasResolver& resolver = {},
    bool strip_background = true,
    const std::vector<CompactedFontEntry>* shared_fonts = nullptr
);

// Typed return value passed back from C++ to Ruffle AS3 ExternalInterface.call(...).
enum class EiValueKind : uint32_t {
    Undefined = 0,
    Bool = 1,
    Number = 2,
    String = 3,
    Null = 4,
    Object = 5, // Semicolon-separated k=v pairs converted to AS3 Object in Rust
    Array = 6,  // Tab-separated items (or empty) converted to AS3 Array in Rust
};

struct EiValue {
    EiValueKind kind = EiValueKind::Undefined;
    std::string text;

    static EiValue undefined() { return {EiValueKind::Undefined, {}}; }
    static EiValue null_val() { return {EiValueKind::Null, {}}; }
    static EiValue from_bool(bool b) { return {EiValueKind::Bool, b ? "true" : "false"}; }
    static EiValue from_number(double n) { return {EiValueKind::Number, std::to_string(n)}; }
    static EiValue from_string(std::string s) { return {EiValueKind::String, std::move(s)}; }
    static EiValue from_object(std::string kv_pairs) { return {EiValueKind::Object, std::move(kv_pairs)}; }
    static EiValue from_array(std::string items = {}) { return {EiValueKind::Array, std::move(items)}; }
};

// Dispatches ExternalInterface calls from UI.package AS3 bytecode to OpenTS4.
class ExternalInterfaceRouter {
public:
    using Handler = std::function<void(const std::string& args)>;
    using QueryHandler = std::function<EiValue(const std::string& args)>;

    ExternalInterfaceRouter();

    // Register a void handler for one of the 12 core ui.* gameplay/UI commands.
    void register_command(const std::string& name, Handler handler);

    // Register a typed query handler returning a value back to AS3.
    void register_query(const std::string& name, QueryHandler handler);

    // Dispatch a command (void) from AS3 ExternalInterface.call(name, args).
    [[nodiscard]] bool dispatch(const std::string& name, const std::string& args) const;

    // Dispatch a call and capture its typed return value for AS3.
    [[nodiscard]] EiValue dispatch_value(const std::string& name, const std::string& args, bool& out_handled) const;

    [[nodiscard]] static bool is_noop_hook(const std::string& name) noexcept;
    [[nodiscard]] static const std::vector<std::string>& core_command_names();

private:
    std::unordered_map<std::string, Handler> handlers_;
    std::unordered_map<std::string, QueryHandler> queries_;
};

} // namespace opents4::gfx
