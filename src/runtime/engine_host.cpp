// src/runtime/engine_host.cpp
//
// Implementation of the headless OpenTS4 runtime host.

#include "runtime/engine_host.hpp"
#include "core/hash.hpp"
#include "core/trace.hpp"

#include <algorithm>
#include <cstdlib>
#include <iomanip>
#include <sstream>
#include <vector>

namespace opents4::runtime {

EngineHost::EngineHost() {
    register_builtin_commands();
}

void EngineHost::register_builtin_commands() {
    commands_.register_command("help", protocol::CommandType::Live,
        [this](const std::vector<std::string>&, std::string& out) {
            std::ostringstream ss;
            ss << "OpenTS4 commands:";
            for (const auto& name : commands_.list_names()) {
                ss << ' ' << name;
            }
            out = ss.str();
            return true;
        });

    commands_.register_command("opents4.version", protocol::CommandType::Live,
        [](const std::vector<std::string>&, std::string& out) {
            out = "OpenTS4 0.1.0 (clean-room C++20 runtime)";
            return true;
        });

    commands_.register_command("opents4.stats", protocol::CommandType::Live,
        [this](const std::vector<std::string>&, std::string& out) {
            std::ostringstream ss;
            ss << "packages=" << resources_.package_count()
               << " unique_resources=" << resources_.unique_resource_count()
               << " overrides=" << resources_.override_count()
               << " strings=" << strings_.size()
               << " omega_sent=" << omega_.total_sent();
            out = ss.str();
            return true;
        });

    commands_.register_command("opents4.hash32", protocol::CommandType::Live,
        [](const std::vector<std::string>& args, std::string& out) {
            if (args.empty()) {
                out = "Usage: opents4.hash32 <text>";
                return false;
            }
            std::ostringstream ss;
            ss << "0x" << std::hex << std::setw(8) << std::setfill('0') << core::fnv32(args[0]);
            out = ss.str();
            return true;
        });

    commands_.register_command("opents4.hash64", protocol::CommandType::Live,
        [](const std::vector<std::string>& args, std::string& out) {
            if (args.empty()) {
                out = "Usage: opents4.hash64 <text>";
                return false;
            }
            std::ostringstream ss;
            ss << "0x" << std::hex << std::setw(16) << std::setfill('0') << core::fnv64(args[0]);
            out = ss.str();
            return true;
        });

    commands_.register_command("opents4.stbl", protocol::CommandType::Live,
        [this](const std::vector<std::string>& args, std::string& out) {
            if (args.empty()) {
                out = "Usage: opents4.stbl <0xKEY>";
                return false;
            }
            const uint32_t key = static_cast<uint32_t>(std::strtoul(args[0].c_str(), nullptr, 0));
            const std::string* hit = strings_.find(key);
            if (!hit) {
                out = "<not found>";
                return false;
            }
            out = *hit;
            return true;
        });

    commands_.register_command("opents4.quit", protocol::CommandType::Live,
        [this](const std::vector<std::string>&, std::string& out) {
            quit_requested_ = true;
            out = "Shutting down OpenTS4.";
            return true;
        });
}

bool EngineHost::mount_game_data(const EngineMountOptions& opts, std::string& summary) {
    std::ostringstream ss;
    std::string err;

    // 1. Mount core simulation DBPF packages using Data/Simulation/Resource.cfg
    // so Preload (-15) overrides DeltaBuild0 (-20) overrides FullBuild0 (-30).
    const auto sim_dir = opts.app_contents_dir / "Data" / "Simulation";
    const auto sim_cfg_path = sim_dir / "Resource.cfg";
    size_t sim_count = 0;
    assets::ResourceCfg sim_cfg;
    if (sim_cfg.load(sim_cfg_path, err)) {
        sim_count = sim_cfg.mount_into(sim_dir, resources_, err);
    } else {
        err.clear();
        sim_count = resources_.mount_directory(sim_dir, 100, err);
    }
    ss << "simulation_packages=" << sim_count;

    // 2. Mount and parse localization STBL package for the requested locale.
    const auto stbl_path = opts.app_contents_dir / "Data" / "Client"
                         / ("Strings_" + opts.locale + ".package");
    std::string stbl_err;
    if (resources_.mount_package(stbl_path, 100, stbl_err)) {
        const auto keys = resources_.keys_of_type(assets::kResourceTypeStbl);
        if (!keys.empty()) {
            std::vector<uint8_t> payload;
            if (resources_.read(keys.front(), payload, stbl_err) && strings_.parse(payload, stbl_err)) {
                ss << " strings=" << strings_.size();
            } else {
                core::log_warn("stbl", stbl_err);
            }
        }
    } else {
        core::log_warn("assets", stbl_err);
    }

    // 2.5. Optionally mount DLC pack simulation packages via each pack's ResourceSimulation.cfg.
    if (!opts.packs_dir.empty()) {
        std::error_code ec;
        if (std::filesystem::exists(opts.packs_dir, ec) && std::filesystem::is_directory(opts.packs_dir, ec)) {
            std::vector<std::filesystem::path> pack_dirs;
            for (const auto& entry : std::filesystem::directory_iterator(opts.packs_dir, ec)) {
                if (entry.is_directory()) {
                    pack_dirs.push_back(entry.path());
                }
            }
            std::sort(pack_dirs.begin(), pack_dirs.end());
            size_t packs_mounted = 0;
            size_t pack_pkgs = 0;
            for (const auto& pd : pack_dirs) {
                const auto pcfg_path = pd / "ResourceSimulation.cfg";
                if (!std::filesystem::exists(pcfg_path, ec)) continue;
                assets::ResourceCfg pcfg;
                std::string perr;
                if (pcfg.load(pcfg_path, perr)) {
                    const size_t n = pcfg.mount_into(pd, resources_, perr);
                    if (n > 0) {
                        ++packs_mounted;
                        pack_pkgs += n;
                    }
                }
            }
            ss << " dlc_packs=" << packs_mounted << " dlc_sim_packages=" << pack_pkgs;
        }
    }

    // 3. Optionally mount CC Mods via Mods/Resource.cfg (TS4 priority rules).
    if (opts.mount_mods && !opts.user_data_dir.empty()) {
        const auto mods_dir = opts.user_data_dir / "Mods";
        const auto cfg_path = mods_dir / "Resource.cfg";
        assets::ResourceCfg cfg;
        std::string cfg_err;
        if (cfg.load(cfg_path, cfg_err)) {
            const size_t mods_mounted = cfg.mount_into(mods_dir, resources_, cfg_err);
            ss << " mod_packages=" << mods_mounted;
        } else {
            core::log_warn("mods", cfg_err);
        }
    }

    ss << " unique_resources=" << resources_.unique_resource_count()
       << " overrides=" << resources_.override_count();
    summary = ss.str();
    return sim_count > 0 || !strings_.empty();
}

bool EngineHost::execute_command(const std::string& line, std::string& output) const {
    return commands_.execute(line, output);
}

} // namespace opents4::runtime
