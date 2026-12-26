// src/assets/resource_cfg.cpp
//
// Implementation of the Resource.cfg parser and glob-based package resolver.
// Supports the standard TS4 patterns:
//   Priority 500
//   PackedFile *.package
//   PackedFile */*.package  (and deeper */.../*.package)

#include "assets/resource_cfg.hpp"

#include <algorithm>
#include <fstream>
#include <sstream>
#include <unordered_set>

namespace opents4::assets {

namespace {

std::string trim(const std::string& s) {
    size_t start = 0;
    while (start < s.size() && (s[start] == ' ' || s[start] == '\t' || s[start] == '\r')) {
        ++start;
    }
    size_t end = s.size();
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\r')) {
        --end;
    }
    return s.substr(start, end - start);
}

// Match a single path segment against a simple wildcard pattern supporting '*'.
bool match_segment(std::string_view pat, std::string_view text) noexcept {
    size_t p = 0;
    size_t t = 0;
    size_t star_p = std::string_view::npos;
    size_t star_t = 0;

    while (t < text.size()) {
        if (p < pat.size() && pat[p] == '*') {
            star_p = p++;
            star_t = t;
        } else if (p < pat.size() && pat[p] == text[t]) {
            ++p;
            ++t;
        } else if (star_p != std::string_view::npos) {
            p = star_p + 1;
            t = ++star_t;
        } else {
            return false;
        }
    }
    while (p < pat.size() && pat[p] == '*') {
        ++p;
    }
    return p == pat.size();
}

std::vector<std::string> split_slash(const std::string& path) {
    std::vector<std::string> parts;
    std::string cur;
    for (char c : path) {
        if (c == '/' || c == '\\') {
            if (!cur.empty()) {
                parts.push_back(cur);
                cur.clear();
            }
        } else {
            cur.push_back(c);
        }
    }
    if (!cur.empty()) {
        parts.push_back(cur);
    }
    return parts;
}

bool match_rel_path(const std::vector<std::string>& pat_parts,
                    const std::vector<std::string>& rel_parts) noexcept {
    if (pat_parts.size() != rel_parts.size()) {
        return false;
    }
    for (size_t i = 0; i < pat_parts.size(); ++i) {
        if (!match_segment(pat_parts[i], rel_parts[i])) {
            return false;
        }
    }
    return true;
}

} // namespace

bool ResourceCfg::load(const std::filesystem::path& cfg_path, std::string& error) {
    std::ifstream in(cfg_path);
    if (!in.is_open()) {
        error = "Failed to open Resource.cfg: " + cfg_path.string();
        return false;
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    return parse(ss.str(), error);
}

bool ResourceCfg::parse(const std::string& text, std::string& error) {
    rules_.clear();
    int32_t current_priority = 500;
    std::istringstream iss(text);
    std::string line;

    while (std::getline(iss, line)) {
        const std::string cleaned = trim(line);
        if (cleaned.empty() || cleaned[0] == '#') {
            continue;
        }

        std::istringstream ls(cleaned);
        std::string keyword;
        ls >> keyword;

        if (keyword == "Priority") {
            int32_t prio = 0;
            if (!(ls >> prio)) {
                error = "Invalid Priority value in Resource.cfg: " + cleaned;
                return false;
            }
            current_priority = prio;
        } else if (keyword == "PackedFile") {
            std::string rest;
            std::getline(ls, rest);
            const std::string pattern = trim(rest);
            if (!pattern.empty()) {
                rules_.push_back(ResourceCfgRule{current_priority, pattern});
            }
        }
        // Other directives (DirectoryFiles, etc.) are safely ignored for now.
    }

    return true;
}

std::vector<std::pair<std::filesystem::path, int32_t>> ResourceCfg::resolve(
    const std::filesystem::path& base_dir
) const {
    std::vector<std::pair<std::filesystem::path, int32_t>> results;
    std::error_code ec;
    if (!std::filesystem::exists(base_dir, ec) || !std::filesystem::is_directory(base_dir, ec)) {
        return results;
    }

    // Enumerate all regular files once to avoid walking deep Mods/ trees repeatedly.
    std::vector<std::pair<std::filesystem::path, std::vector<std::string>>> all_files;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(
             base_dir, std::filesystem::directory_options::skip_permission_denied, ec)) {
        if (!entry.is_regular_file()) {
            continue;
        }
        const auto rel = std::filesystem::relative(entry.path(), base_dir, ec);
        if (ec) {
            ec.clear();
            continue;
        }
        all_files.emplace_back(entry.path(), split_slash(rel.generic_string()));
    }

    std::sort(all_files.begin(), all_files.end(),
              [](const auto& a, const auto& b) { return a.first < b.first; });

    std::unordered_set<std::string> seen;
    for (const auto& rule : rules_) {
        const auto pat_parts = split_slash(rule.pattern);
        for (const auto& [full_path, rel_parts] : all_files) {
            if (match_rel_path(pat_parts, rel_parts)) {
                const std::string key = full_path.string();
                if (seen.insert(key).second) {
                    results.emplace_back(full_path, rule.priority);
                }
            }
        }
    }

    return results;
}

size_t ResourceCfg::mount_into(
    const std::filesystem::path& base_dir,
    ResourceManager& mgr,
    std::string& error
) const {
    const auto matched = resolve(base_dir);
    size_t mounted = 0;
    for (const auto& [path, priority] : matched) {
        std::string pkg_err;
        if (mgr.mount_package(path, priority, pkg_err)) {
            ++mounted;
        } else if (error.empty()) {
            error = pkg_err;
        }
    }
    return mounted;
}

} // namespace opents4::assets
