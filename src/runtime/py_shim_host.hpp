// src/runtime/py_shim_host.hpp
//
// Optional embedded Python 3.7 shim host (enabled via -DOPENTS4_ENABLE_PYTHON37=ON
// when matching the Python 3.7 framework architecture). Registers OpenTS4 native
// C-extension modules (_hashutil, _omega, _telemetry, _perf_api, _trace) directly
// into Python's inittab so real .ts4script modules can import them cleanly.

#pragma once

#include "runtime/engine_host.hpp"

#include <cstdint>
#include <span>
#include <string>

namespace opents4::runtime {

class PythonShimHost {
public:
    explicit PythonShimHost(EngineHost& host) noexcept : host_(host) {}
    ~PythonShimHost();

    PythonShimHost(const PythonShimHost&) = delete;
    PythonShimHost& operator=(const PythonShimHost&) = delete;

    // Register native shims and initialize the embedded Python 3.7 interpreter.
    bool initialize(std::string& error);

    // Execute a small Python snippet inside the initialized interpreter.
    bool run_string(const std::string& code, std::string& error);

    // Inject raw bytes into __main__.<name> without string/hex copying overhead.
    bool set_bytes_global(const std::string& name, std::span<const uint8_t> bytes, std::string& error);

    [[nodiscard]] bool is_initialized() const noexcept { return initialized_; }

private:
    [[maybe_unused]] EngineHost& host_;
    bool initialized_ = false;
};

} // namespace opents4::runtime
