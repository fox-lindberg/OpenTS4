// src/gfx/ruffle_host.hpp
//
// C++ RAII wrapper around the Rust `crates/opents4_ruffle` staticlib C ABI
// embedding ruffle_core + headless ruffle_render_wgpu.
// Routes AS3 ExternalInterface.call(...) straight into ExternalInterfaceRouter.

#pragma once

#include "gfx/gfx_swf_shim.hpp"

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace opents4::gfx {

class RuffleHost {
public:
    RuffleHost() = default;
    ~RuffleHost();

    RuffleHost(const RuffleHost&) = delete;
    RuffleHost& operator=(const RuffleHost&) = delete;

    // Initialize the headless Ruffle player at (width x height) RGBA.
    [[nodiscard]] bool init(uint32_t width, uint32_t height, ExternalInterfaceRouter* router);
    void shutdown() noexcept;

    // Load standard uncompressed FWS SWF bytes produced by rewrite_gfx_to_swf().
    [[nodiscard]] bool load_swf(std::span<const uint8_t> swf_bytes);

    // Advance AVM2 execution and timelines by `dt_ms` milliseconds.
    void tick(double dt_ms);

    // Render current frame into tightly-packed RGBA8 buffer (`width * height * 4`).
    [[nodiscard]] bool render_rgba(std::vector<uint8_t>& out_rgba);

    // Forward mouse events (kind: 0=move, 1=down, 2=up; button: 1=left, 2=right, 3=middle).
    void send_mouse(uint32_t kind, double x, double y, uint32_t button);

    // Forward key events (kind: 0=down, 1=up).
    void send_key(uint32_t kind, uint32_t key_code);

    // Push a UI message into AS3 CommunicationManager.SendUIMessage(msg_name, obj)
    // via the OpenTS4.SendUIMessage ExternalInterface callback registered by bootstrap.
    [[nodiscard]] bool send_ui_message(const std::string& msg_name, const std::string& kv_pairs);

    // Push a nested JSON payload (Objects/Arrays/primitives) into CommunicationManager.SendUIMessage.
    [[nodiscard]] bool send_ui_message_json(const std::string& msg_name, const std::string& json_payload);

    [[nodiscard]] bool available() const noexcept;
    [[nodiscard]] bool active() const noexcept { return handle_ != nullptr && loaded_; }
    [[nodiscard]] uint32_t width() const noexcept { return width_; }
    [[nodiscard]] uint32_t height() const noexcept { return height_; }

private:
    void* handle_ = nullptr;
    ExternalInterfaceRouter* router_ = nullptr;
    uint32_t width_ = 0;
    uint32_t height_ = 0;
    bool loaded_ = false;
};

} // namespace opents4::gfx
