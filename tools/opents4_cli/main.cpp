// tools/opents4_cli/main.cpp
//
// Headless OpenTS4 runtime executable.
// Mounts core game packages (and optionally CC Mods via Mods/Resource.cfg),
// then executes either a single --exec command or runs an interactive console.

#include "runtime/engine_host.hpp"

#include <iostream>
#include <string>

int main(int argc, char** argv) {
    opents4::runtime::EngineMountOptions opts;
    std::string exec_cmd;

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--app-dir" && i + 1 < argc) {
            opts.app_contents_dir = argv[++i];
        } else if (arg == "--user-dir" && i + 1 < argc) {
            opts.user_data_dir = argv[++i];
        } else if (arg == "--locale" && i + 1 < argc) {
            opts.locale = argv[++i];
        } else if (arg == "--mount-mods") {
            opts.mount_mods = true;
        } else if (arg == "--exec" && i + 1 < argc) {
            exec_cmd = argv[++i];
        } else if (arg == "--help") {
            std::cout << "Usage: " << argv[0]
                      << " [--app-dir <Contents>] [--user-dir <TS4UserData>]"
                      << " [--locale ENG_US] [--mount-mods] [--exec \"<cmd>\"]\n";
            return 0;
        }
    }

    opents4::runtime::EngineHost host;
    if (!opts.app_contents_dir.empty()) {
        std::string summary;
        if (host.mount_game_data(opts, summary)) {
            std::cout << "Mounted: " << summary << '\n';
        } else {
            std::cerr << "Warning: no core game data mounted (" << summary << ")\n";
        }
    }

    if (!exec_cmd.empty()) {
        std::string out;
        const bool ok = host.execute_command(exec_cmd, out);
        std::cout << out << '\n';
        return ok ? 0 : 1;
    }

    std::cout << "OpenTS4 headless console (type 'help' or 'opents4.quit').\n";
    std::string line;
    while (!host.quit_requested() && std::cout << "> " && std::getline(std::cin, line)) {
        if (line.empty()) {
            continue;
        }
        std::string out;
        host.execute_command(line, out);
        std::cout << out << '\n';
    }
    return 0;
}
