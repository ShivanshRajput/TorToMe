#include "config.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>

namespace fs = std::filesystem;

namespace {

std::string trim_copy(std::string s) {
    auto not_space = [](unsigned char ch) { return !std::isspace(ch); };
    s.erase(s.begin(), std::find_if(s.begin(), s.end(), not_space));
    s.erase(std::find_if(s.rbegin(), s.rend(), not_space).base(), s.end());
    return s;
}

std::string get_home_dir() {
#ifdef _WIN32
    if (const char* up = std::getenv("USERPROFILE"); up && *up != '\0') return up;
#else
    if (const char* home = std::getenv("HOME"); home && *home != '\0') return home;
#endif
    return "";
}

std::string read_xdg_download_dir(const std::string& home) {
    if (const char* env_dir = std::getenv("XDG_DOWNLOAD_DIR"); env_dir && *env_dir != '\0') {
        return env_dir;
    }
    if (home.empty()) return "";

    std::ifstream file(fs::path(home) / ".config" / "user-dirs.dirs");
    if (!file) return "";

    std::string line;
    const std::string prefix = "XDG_DOWNLOAD_DIR=";
    while (std::getline(file, line)) {
        line = trim_copy(line);
        if (line.empty() || line[0] == '#') continue;
        if (line.rfind(prefix, 0) != 0) continue;

        std::string val = trim_copy(line.substr(prefix.size()));
        if (val.size() >= 2 && val.front() == '"' && val.back() == '"') {
            val = val.substr(1, val.size() - 2);
        }
        const std::string home_token = "$HOME";
        if (val.rfind(home_token, 0) == 0) {
            val = home + val.substr(home_token.size());
        }
        return val;
    }
    return "";
}

} // namespace

std::string expand_user_path(const std::string& raw_path) {
    std::string path = trim_copy(raw_path);
    if (path.size() >= 2 &&
        ((path.front() == '"' && path.back() == '"') ||
         (path.front() == '\'' && path.back() == '\''))) {
        path = trim_copy(path.substr(1, path.size() - 2));
    } else {
        // Unescape shell-style backslash escapes from dragged-and-dropped paths on Linux/macOS
        std::string unescaped;
        unescaped.reserve(path.size());
        for (std::size_t i = 0; i < path.size(); ++i) {
            if (path[i] == '\\' && i + 1 < path.size() &&
                (path[i + 1] == ' ' || path[i + 1] == '\'' || path[i + 1] == '"' ||
                 path[i + 1] == '(' || path[i + 1] == ')' || path[i + 1] == '[' ||
                 path[i + 1] == ']' || path[i + 1] == '&' || path[i + 1] == '\\')) {
                unescaped.push_back(path[++i]);
            } else {
                unescaped.push_back(path[i]);
            }
        }
        path = std::move(unescaped);
    }

    if (path.empty()) return path;

    if (path == "~" || (path.size() >= 2 && path[0] == '~' && (path[1] == '/' || path[1] == '\\'))) {
        std::string home = get_home_dir();
        if (!home.empty()) {
            return (fs::path(home) / path.substr(path == "~" ? 1 : 2)).string();
        }
    }
    return path;
}

bool is_existing_torrent_file(const std::string& raw_path) {
    std::string expanded = expand_user_path(raw_path);
    if (expanded.empty()) return false;
    std::error_code ec;
    if (!fs::exists(expanded, ec) || !fs::is_regular_file(expanded, ec)) {
        return false;
    }
    std::string ext = fs::path(expanded).extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    return ext == ".torrent";
}

std::string detect_downloads_dir() {
    std::string home = get_home_dir();

#ifndef _WIN32
    std::string xdg = read_xdg_download_dir(home);
    if (!xdg.empty()) {
        std::error_code ec;
        if (fs::exists(xdg, ec) && fs::is_directory(xdg, ec)) {
            return xdg;
        }
        if (!home.empty()) {
            return xdg;
        }
    }
#endif

    if (!home.empty()) {
        return (fs::path(home) / "Downloads").string();
    }

    std::error_code ec;
    fs::path cwd = fs::current_path(ec);
    if (!ec) {
        return (cwd / "downloads").string();
    }
    return "./downloads";
}

std::string get_resume_dir() {
#if defined(_WIN32)
    if (const char* local = std::getenv("LOCALAPPDATA"); local && *local != '\0') {
        return (fs::path(local) / "tor_to_me" / "resume").string();
    }
    std::string home = get_home_dir();
    if (!home.empty()) return (fs::path(home) / "tor_to_me" / "resume").string();
    return "./tor_to_me_resume";
#elif defined(__APPLE__)
    std::string home = get_home_dir();
    if (!home.empty()) return (fs::path(home) / "Library" / "Caches" / "tor_to_me" / "resume").string();
    return "./tor_to_me_resume";
#else
    if (const char* xdg = std::getenv("XDG_STATE_HOME"); xdg && *xdg != '\0') {
        return (fs::path(xdg) / "tor_to_me" / "resume").string();
    }
    std::string home = get_home_dir();
    if (!home.empty()) return (fs::path(home) / ".local" / "state" / "tor_to_me" / "resume").string();
    return "./tor_to_me_resume";
#endif
}

namespace {

// Lives next to the resume folder. Bump the version if the notice text changes
// in a way that users should accept again.
fs::path notice_marker_path() {
    return fs::path(get_resume_dir()).parent_path() / "legal_notice_accepted_v2";
}

} // namespace

bool is_notice_accepted() {
    std::error_code ec;
    return fs::is_regular_file(notice_marker_path(), ec);
}

bool save_notice_accepted() {
    const fs::path marker = notice_marker_path();
    std::error_code ec;
    if (!marker.parent_path().empty()) {
        fs::create_directories(marker.parent_path(), ec);
        if (ec) return false;
    }
    std::ofstream out(marker, std::ios::trunc);
    out << "accepted\n";
    out.close();
    return !out.fail();
}

std::string format_mbps_limit(double mbps) {
    if (!std::isfinite(mbps) || mbps <= 0.0) return "unlimited";
    std::ostringstream oss;
    double rounded = std::round(mbps * 100.0) / 100.0;
    if (std::abs(rounded - std::round(rounded)) < 0.005) {
        oss << static_cast<long long>(std::round(rounded)) << " Mbps";
    } else {
        oss << std::fixed << std::setprecision(2) << rounded << " Mbps";
    }
    oss << " (~" << std::fixed << std::setprecision(2) << (mbps / 8.0) << " MB/s)";
    return oss.str();
}

long long get_free_space_bytes(const std::string& path) {
    std::error_code ec;
    fs::path probe(path);
    if (probe.empty()) probe = fs::current_path(ec);
    else if (probe.is_relative()) probe = fs::absolute(probe, ec);

    // Walk up until we hit an existing directory so space() works before creation
    while (!probe.empty() && !fs::exists(probe, ec)) {
        fs::path parent = probe.parent_path();
        if (parent == probe) break;
        probe = parent;
    }

    if (probe.empty()) return -1;
    fs::space_info info = fs::space(probe, ec);
    if (ec) return -1;
    return static_cast<long long>(info.available);
}

std::string get_download_path(const std::string& user_path, const std::string& default_path) {
    std::string path = expand_user_path(user_path);
    if (path.empty()) {
        path = default_path;
    }
    std::error_code ec;
    fs::create_directories(path, ec);
    if (ec) {
        std::cerr << "Could not create download directory '" << path << "': " << ec.message() << '\n';
        return "";
    }
    return path;
}

bool check_space(const std::string& path, long long required_bytes) {
    long long free_bytes = get_free_space_bytes(path);
    if (free_bytes < 0) {
        std::cerr << "Could not check free space!\n";
        return false;
    }
    std::cout << "Available space in " << path << ": " << (free_bytes / (1024 * 1024)) << " MB\n";
    if (required_bytes > 0 && free_bytes < required_bytes) {
        std::cerr << "Not enough space. Required: " << (required_bytes / (1024 * 1024))
                  << " MB, Available: " << (free_bytes / (1024 * 1024)) << " MB\n";
        return false;
    }
    return true;
}
