// tools/opents4_viewer/live_metal_mode.hpp
//
// Hardware-accelerated Metal (SDL_GPU) live lot viewer mode for opents4_viewer.
// Streams real placed objects & Sims from opents4_pyboot (--connect <port>),
// resolves OBJD -> VPXY -> MODL -> MATD -> DST from user-owned archives,
// and renders the entire lot with grounded grass, sky lighting, and floor cutaway.

#pragma once

#include <string>

namespace opents4::viewer {

struct LiveMetalOptions {
    int connect_port = 0; // Optional TCP port for opents4_pyboot live Sim streaming
    std::string app_dir;  // Empty = auto-discover macOS TS4 install
    std::string packs_dir;
    std::string save_path; // Optional hidden dev override for skipping MainMenu save pick
};

int run_live_metal_viewer(const LiveMetalOptions& opts);

} // namespace opents4::viewer
