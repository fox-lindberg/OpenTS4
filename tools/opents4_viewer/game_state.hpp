// tools/opents4_viewer/game_state.hpp
//
// Top-level startup and gameplay state machine for opents4_viewer.
//   IntroMovie     -> brief skippable splash / intro frame
//   LoadingInitial -> background-thread mount of TS4 DBPF + UI.package archives
//   MainMenu       -> clickable Slot_*.save selector & options
//   LoadingLot     -> parse selected save's LDNB v3 + ZoneObjectData and upload meshes
//   InLot          -> active Metal 3D lot renderer with HUD and pause/return-to-menu

#pragma once

#include <cstdint>
#include <string>

namespace opents4::viewer {

enum class GameState {
    IntroMovie,
    LoadingInitial,
    MainMenu,
    LoadingLot,
    InLot,
};

struct DiscoveredSave {
    std::string path;
    std::string filename;
    std::string label; // Human-readable entry shown in MainMenu save list
    uint64_t size_bytes = 0;
};

} // namespace opents4::viewer
