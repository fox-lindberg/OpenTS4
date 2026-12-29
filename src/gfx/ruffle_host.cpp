// src/gfx/ruffle_host.cpp
//
// Implementation of the C++ RAII wrapper around crates/opents4_ruffle.

#include "gfx/ruffle_host.hpp"

#include <algorithm>
#include <cstring>
#include <iostream>

#ifdef OPENTS4_WITH_RUFFLE
extern "C" {
using OpenTs4RuffleExtCb = uint32_t (*)(
    void* userdata,
    const char* name,
    const char* args,
    char* out_buf,
    size_t out_cap
);

void* opents4_ruffle_create(uint32_t width, uint32_t height, OpenTs4RuffleExtCb ext_cb, void* ext_userdata);
bool opents4_ruffle_load_swf(void* handle, const uint8_t* swf_bytes, size_t swf_len);
void opents4_ruffle_tick(void* handle, double dt_ms);
bool opents4_ruffle_render_rgba(void* handle, uint8_t* out_rgba, size_t out_len);
void opents4_ruffle_send_mouse(void* handle, uint32_t kind, double x, double y, uint32_t button);
void opents4_ruffle_send_key(void* handle, uint32_t kind, uint32_t key_code);
bool opents4_ruffle_send_ui_message(void* handle, const char* msg_name, const char* kv_pairs);
bool opents4_ruffle_send_ui_message_json(void* handle, const char* msg_name, const char* json_payload);
void opents4_ruffle_destroy(void* handle);
} // extern "C"

namespace {
uint32_t ruffle_ext_trampoline(
    void* userdata,
    const char* name,
    const char* args,
    char* out_buf,
    size_t out_cap
) {
    if (!userdata || !name) return 0u;
    auto* router = static_cast<opents4::gfx::ExternalInterfaceRouter*>(userdata);
    const std::string cmd(name);
    const std::string arg_str = args ? std::string(args) : std::string{};
    bool handled = false;
    const opents4::gfx::EiValue val = router->dispatch_value(cmd, arg_str, handled);
    if (!handled) {
        std::cout << "[Ruffle EI noop] " << cmd << "(" << arg_str << ")\n";
    }
    if (out_buf && out_cap > 0) {
        const size_t n = std::min(val.text.size(), out_cap - 1);
        std::memcpy(out_buf, val.text.data(), n);
        out_buf[n] = '\0';
    }
    return static_cast<uint32_t>(val.kind);
}
} // namespace
#endif

namespace opents4::gfx {

RuffleHost::~RuffleHost() {
    shutdown();
}

bool RuffleHost::available() const noexcept {
#ifdef OPENTS4_WITH_RUFFLE
    return true;
#else
    return false;
#endif
}

bool RuffleHost::init(uint32_t width, uint32_t height, ExternalInterfaceRouter* router) {
    shutdown();
#ifdef OPENTS4_WITH_RUFFLE
    router_ = router;
    width_ = width ? width : 1;
    height_ = height ? height : 1;
    handle_ = opents4_ruffle_create(width_, height_, ruffle_ext_trampoline, router_);
    return handle_ != nullptr;
#else
    (void)width;
    (void)height;
    (void)router;
    return false;
#endif
}

void RuffleHost::shutdown() noexcept {
#ifdef OPENTS4_WITH_RUFFLE
    if (handle_) {
        opents4_ruffle_destroy(handle_);
        handle_ = nullptr;
    }
#endif
    loaded_ = false;
    width_ = 0;
    height_ = 0;
}

bool RuffleHost::load_swf(std::span<const uint8_t> swf_bytes) {
#ifdef OPENTS4_WITH_RUFFLE
    if (!handle_ || swf_bytes.empty()) return false;
    loaded_ = opents4_ruffle_load_swf(handle_, swf_bytes.data(), swf_bytes.size());
    return loaded_;
#else
    (void)swf_bytes;
    return false;
#endif
}

void RuffleHost::tick(double dt_ms) {
#ifdef OPENTS4_WITH_RUFFLE
    if (handle_ && loaded_) {
        opents4_ruffle_tick(handle_, dt_ms);
    }
#else
    (void)dt_ms;
#endif
}

bool RuffleHost::render_rgba(std::vector<uint8_t>& out_rgba) {
#ifdef OPENTS4_WITH_RUFFLE
    if (!handle_ || !loaded_) return false;
    const size_t needed = static_cast<size_t>(width_) * static_cast<size_t>(height_) * 4u;
    out_rgba.resize(needed);
    return opents4_ruffle_render_rgba(handle_, out_rgba.data(), out_rgba.size());
#else
    (void)out_rgba;
    return false;
#endif
}

void RuffleHost::send_mouse(uint32_t kind, double x, double y, uint32_t button) {
#ifdef OPENTS4_WITH_RUFFLE
    if (handle_ && loaded_) {
        opents4_ruffle_send_mouse(handle_, kind, x, y, button);
    }
#else
    (void)kind; (void)x; (void)y; (void)button;
#endif
}

void RuffleHost::send_key(uint32_t kind, uint32_t key_code) {
#ifdef OPENTS4_WITH_RUFFLE
    if (handle_ && loaded_) {
        opents4_ruffle_send_key(handle_, kind, key_code);
    }
#else
    (void)kind; (void)key_code;
#endif
}

bool RuffleHost::send_ui_message(const std::string& msg_name, const std::string& kv_pairs) {
#ifdef OPENTS4_WITH_RUFFLE
    if (handle_ && loaded_) {
        return opents4_ruffle_send_ui_message(handle_, msg_name.c_str(), kv_pairs.c_str());
    }
    return false;
#else
    (void)msg_name; (void)kv_pairs;
    return false;
#endif
}

bool RuffleHost::send_ui_message_json(const std::string& msg_name, const std::string& json_payload) {
#ifdef OPENTS4_WITH_RUFFLE
    if (handle_ && loaded_) {
        return opents4_ruffle_send_ui_message_json(handle_, msg_name.c_str(), json_payload.c_str());
    }
    return false;
#else
    (void)msg_name; (void)json_payload;
    return false;
#endif
}

} // namespace opents4::gfx
