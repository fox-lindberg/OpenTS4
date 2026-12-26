// src/protocol/omega_bus.cpp
//
// Thread-safe implementation of the clean-room _omega message bus.

#include "protocol/omega_bus.hpp"

namespace opents4::protocol {

void OmegaBus::subscribe(uint32_t msg_id, OmegaHandler handler) {
    std::lock_guard<std::mutex> lock(mutex_);
    handlers_[msg_id].push_back(std::move(handler));
}

void OmegaBus::set_default_handler(OmegaHandler handler) {
    std::lock_guard<std::mutex> lock(mutex_);
    default_handler_ = std::move(handler);
}

bool OmegaBus::send(uint64_t session_id, uint32_t msg_id, std::vector<uint8_t> payload) {
    OmegaMessage msg{session_id, msg_id, std::move(payload)};

    // Copy handlers under lock so callbacks can re-enter subscribe/send safely.
    std::vector<OmegaHandler> targets;
    OmegaHandler fallback;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        ++total_sent_;
        const auto it = handlers_.find(msg_id);
        if (it != handlers_.end()) {
            targets = it->second;
        }
        fallback = default_handler_;
    }

    bool delivered = false;
    for (const auto& fn : targets) {
        if (fn) {
            fn(msg);
            delivered = true;
        }
    }
    if (!delivered && fallback) {
        fallback(msg);
        delivered = true;
    }
    return delivered;
}

} // namespace opents4::protocol
