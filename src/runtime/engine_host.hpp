// src/runtime/engine_host.hpp
//
// Headless OpenTS4 runtime host tying together Layer 0 (core), Layer 1
// (ResourceManager, ResourceCfg, StringTable), and Layer 2 (OmegaBus,
// CommandRegistry). Designed to run standalone or host an embedded Python 3.7
// script interpreter for .ts4script mod compatibility.

#pragma once

#include "assets/resource_cfg.hpp"
#include "assets/resourceman.hpp"
#include "assets/stbl.hpp"
#include "protocol/commands.hpp"
#include "protocol/omega_bus.hpp"

#include <filesystem>
#include <string>

namespace opents4::runtime {

struct EngineMountOptions {
    std::filesystem::path app_contents_dir;   // e.g. ".../The Sims 4.app/Contents"
    std::filesystem::path packs_dir;          // e.g. ".../The Sims 4 Packs" (optional DLC tuning)
    std::filesystem::path user_data_dir;      // e.g. ".../Documents/Electronic Arts/The Sims 4"
    bool mount_mods = false;                  // When true, parse Mods/Resource.cfg.
    std::string locale = "ENG_US";            // Used to locate Strings_<locale>.package.
};

class EngineHost {
public:
    EngineHost();

    // Register built-in OpenTS4 console commands on the CommandRegistry.
    void register_builtin_commands();

    // Mount core simulation packages, localization STBL, and optionally CC Mods.
    // Returns true if at least the core data directory was processed cleanly.
    bool mount_game_data(const EngineMountOptions& opts, std::string& summary);

    // Execute a single console command through the host's CommandRegistry.
    bool execute_command(const std::string& line, std::string& output) const;

    [[nodiscard]] assets::ResourceManager& resources() noexcept { return resources_; }
    [[nodiscard]] const assets::ResourceManager& resources() const noexcept { return resources_; }
    [[nodiscard]] assets::StringTable& strings() noexcept { return strings_; }
    [[nodiscard]] const assets::StringTable& strings() const noexcept { return strings_; }
    [[nodiscard]] protocol::OmegaBus& omega() noexcept { return omega_; }
    [[nodiscard]] protocol::CommandRegistry& commands() noexcept { return commands_; }
    [[nodiscard]] bool quit_requested() const noexcept { return quit_requested_; }

private:
    assets::ResourceManager resources_;
    assets::StringTable strings_;
    protocol::OmegaBus omega_;
    protocol::CommandRegistry commands_;
    bool quit_requested_ = false;
};

} // namespace opents4::runtime
