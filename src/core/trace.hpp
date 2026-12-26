// src/core/trace.cpp
//
// Minimal structured logging helper mirroring the _trace channel concept.
// Keeps formatting lightweight and thread-safe enough for CLI and engine boot.

#pragma once

#include <string_view>

namespace opents4::core {

enum class LogLevel {
    Debug,
    Info,
    Warn,
    Error,
};

void log(LogLevel level, std::string_view channel, std::string_view message);
void log_debug(std::string_view channel, std::string_view message);
void log_info(std::string_view channel, std::string_view message);
void log_warn(std::string_view channel, std::string_view message);
void log_error(std::string_view channel, std::string_view message);
void set_log_level(LogLevel level) noexcept;
[[nodiscard]] LogLevel get_log_level() noexcept;

} // namespace opents4::core
