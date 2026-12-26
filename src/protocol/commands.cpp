// src/protocol/commands.cpp
//
// Implementation of the case-insensitive console command registry.

#include "protocol/commands.hpp"

#include <algorithm>
#include <sstream>

namespace opents4::protocol {

namespace {

std::string normalize_name(std::string_view raw) {
    std::string out(raw);
    for (char& ch : out) {
        if (ch >= 'A' && ch <= 'Z') {
            ch = static_cast<char>(ch + ('a' - 'A'));
        }
    }
    return out;
}

std::vector<std::string> tokenize(std::string_view line) {
    std::vector<std::string> tokens;
    std::string cur;
    bool in_quotes = false;

    for (char ch : line) {
        if (ch == '"') {
            in_quotes = !in_quotes;
        } else if (!in_quotes && (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n')) {
            if (!cur.empty()) {
                tokens.push_back(std::move(cur));
                cur.clear();
            }
        } else {
            cur.push_back(ch);
        }
    }
    if (!cur.empty()) {
        tokens.push_back(std::move(cur));
    }
    return tokens;
}

} // namespace

void CommandRegistry::register_command(std::string name, CommandType type, CommandHandler handler) {
    const std::string key = normalize_name(name);
    commands_[key] = CommandEntry{key, type, std::move(handler)};
}

bool CommandRegistry::execute(std::string_view command_line, std::string& output) const {
    const auto tokens = tokenize(command_line);
    if (tokens.empty()) {
        output = "Empty command";
        return false;
    }

    const std::string key = normalize_name(tokens.front());
    const auto it = commands_.find(key);
    if (it == commands_.end() || !it->second.handler) {
        output = "Unknown command: " + tokens.front();
        return false;
    }

    std::vector<std::string> args(tokens.begin() + 1, tokens.end());
    return it->second.handler(args, output);
}

bool CommandRegistry::has_command(std::string_view name) const {
    return commands_.find(normalize_name(name)) != commands_.end();
}

std::vector<std::string> CommandRegistry::list_names() const {
    std::vector<std::string> names;
    names.reserve(commands_.size());
    for (const auto& [name, _] : commands_) {
        names.push_back(name);
    }
    std::sort(names.begin(), names.end());
    return names;
}

} // namespace opents4::protocol
