// src/protocol/commands.hpp
//
// Clean-room command registry mirroring _commands / sims4.commands.
// Allows engine subsystems and script mods to register console commands and
// dispatch tokenized command lines safely.

#pragma once

#include <functional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace opents4::protocol {

// Command type tags matching Sims 4's command privilege tiers.
enum class CommandType : int {
    Live       = 1,
    Cheat      = 4,
    Automation = 5,
    DebugOnly  = 6,
};

using CommandHandler = std::function<bool(const std::vector<std::string>& args, std::string& output)>;

struct CommandEntry {
    std::string name;
    CommandType type = CommandType::Live;
    CommandHandler handler;
};

class CommandRegistry {
public:
    CommandRegistry() = default;

    // Register (or replace) a console command handler by name (case-insensitive).
    void register_command(std::string name, CommandType type, CommandHandler handler);

    // Execute a single command line such as "opents4.version" or "echo hello world".
    // Returns false if the command is unknown or the handler reports failure.
    bool execute(std::string_view command_line, std::string& output) const;

    [[nodiscard]] bool has_command(std::string_view name) const;
    [[nodiscard]] size_t size() const noexcept { return commands_.size(); }
    [[nodiscard]] std::vector<std::string> list_names() const;

private:
    std::unordered_map<std::string, CommandEntry> commands_;
};

} // namespace opents4::protocol
