// tests/test_m4.cpp
//
// Unit tests for Milestone 4 EngineHost built-in console commands and stats.

#include "runtime/engine_host.hpp"

#include <iostream>
#include <string>

int run_m4_tests() {
    int failures = 0;
    opents4::runtime::EngineHost host;
    std::string out;

    if (!host.execute_command("opents4.version", out) || out.find("OpenTS4") == std::string::npos) {
        std::cerr << "[FAIL] opents4.version unexpected output: '" << out << "'\n";
        ++failures;
    }
    if (!host.execute_command("opents4.hash32 foobar", out) || out != "0x31f0b262") {
        std::cerr << "[FAIL] opents4.hash32 foobar mismatch: '" << out << "'\n";
        ++failures;
    }
    if (!host.execute_command("help", out) || out.find("opents4.stats") == std::string::npos) {
        std::cerr << "[FAIL] help output missing opents4.stats: '" << out << "'\n";
        ++failures;
    }
    if (!host.execute_command("opents4.stats", out) || out.find("packages=0") == std::string::npos) {
        std::cerr << "[FAIL] opents4.stats unexpected output: '" << out << "'\n";
        ++failures;
    }
    if (host.quit_requested() || !host.execute_command("opents4.quit", out) || !host.quit_requested()) {
        std::cerr << "[FAIL] opents4.quit did not set quit flag\n";
        ++failures;
    }

    return failures;
}
