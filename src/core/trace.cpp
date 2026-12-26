// src/core/trace.cpp
//
// Thread-safe minimal stderr logger for OpenTS4 subsystems.

#include "core/trace.hpp"

#include <atomic>
#include <iostream>
#include <mutex>

namespace opents4::core {

namespace {

std::atomic<LogLevel> g_min_level{LogLevel::Info};
std::mutex g_log_mutex;

const char* level_tag(LogLevel level) noexcept {
    switch (level) {
        case LogLevel::Debug: return "DEBUG";
        case LogLevel::Info:  return "INFO";
        case LogLevel::Warn:  return "WARN";
        case LogLevel::Error: return "ERROR";
    }
    return "INFO";
}

} // namespace

void set_log_level(LogLevel level) noexcept {
    g_min_level.store(level, std::memory_order_relaxed);
}

LogLevel get_log_level() noexcept {
    return g_min_level.load(std::memory_order_relaxed);
}

void log(LogLevel level, std::string_view channel, std::string_view message) {
    if (static_cast<int>(level) < static_cast<int>(get_log_level())) {
        return;
    }
    std::lock_guard<std::mutex> lock(g_log_mutex);
    std::cerr << '[' << level_tag(level) << "] [" << channel << "] " << message << '\n';
}

void log_debug(std::string_view channel, std::string_view message) {
    log(LogLevel::Debug, channel, message);
}

void log_info(std::string_view channel, std::string_view message) {
    log(LogLevel::Info, channel, message);
}

void log_warn(std::string_view channel, std::string_view message) {
    log(LogLevel::Warn, channel, message);
}

void log_error(std::string_view channel, std::string_view message) {
    log(LogLevel::Error, channel, message);
}

} // namespace opents4::core
