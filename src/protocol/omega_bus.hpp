// src/protocol/omega_bus.hpp
//
// Clean-room implementation of The Sims 4's _omega.send message bus.
// Preserves the decoupled Simulation -> Client message architecture so
// simulation logic (including future Python 3.7 shims) stays independent
// of the renderer and UI shell.

#pragma once

#include <cstdint>
#include <functional>
#include <mutex>
#include <unordered_map>
#include <vector>

namespace opents4::protocol {

// Envelope delivered across the _omega boundary (session + msg_id + protobuf bytes).
struct OmegaMessage {
    uint64_t session_id = 0;
    uint32_t msg_id = 0;
    std::vector<uint8_t> payload;
};

using OmegaHandler = std::function<void(const OmegaMessage&)>;

class OmegaBus {
public:
    OmegaBus() = default;

    // Register a listener for a specific protocol message ID.
    void subscribe(uint32_t msg_id, OmegaHandler handler);

    // Register a catch-all listener invoked for every sent message (useful for tracing/tests).
    void set_default_handler(OmegaHandler handler);

    // Deliver a serialized message matching _omega.send(session_id, msg_id, payload).
    // Returns true if at least one handler received the message.
    bool send(uint64_t session_id, uint32_t msg_id, std::vector<uint8_t> payload);

    [[nodiscard]] uint64_t total_sent() const noexcept { return total_sent_; }

private:
    std::mutex mutex_;
    std::unordered_map<uint32_t, std::vector<OmegaHandler>> handlers_;
    OmegaHandler default_handler_;
    uint64_t total_sent_ = 0;
};

} // namespace opents4::protocol
