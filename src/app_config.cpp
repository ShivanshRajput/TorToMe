#include "app_config.h"
#include "config.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <sstream>

namespace fs = std::filesystem;

namespace {

std::string trim_copy(std::string s) {
    auto not_space = [](unsigned char ch) { return !std::isspace(ch); };
    s.erase(s.begin(), std::find_if(s.begin(), s.end(), not_space));
    s.erase(std::find_if(s.rbegin(), s.rend(), not_space).base(), s.end());
    return s;
}

std::string to_lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    return s;
}

bool parse_bool(const std::string& val, bool fallback) {
    std::string v = to_lower(trim_copy(val));
    if (v == "1" || v == "true" || v == "yes" || v == "on") return true;
    if (v == "0" || v == "false" || v == "no" || v == "off") return false;
    return fallback;
}

double parse_non_negative_double(const std::string& val, double fallback) {
    try {
        std::size_t idx = 0;
        double d = std::stod(val, &idx);
        if (idx != val.size() || !std::isfinite(d) || d < 0.0) return fallback;
        return d;
    } catch (...) {
        return fallback;
    }
}

std::string env_str(const char* name) {
    const char* val = std::getenv(name);
    return (val && *val != '\0') ? std::string(val) : std::string();
}

} // namespace

std::string get_config_dir() {
#if defined(_WIN32)
    std::string appdata = env_str("APPDATA");
    if (!appdata.empty()) return (fs::path(appdata) / "tor_to_me").string();
    std::string up = env_str("USERPROFILE");
    if (!up.empty()) return (fs::path(up) / "tor_to_me").string();
    return "./tor_to_me_config";
#elif defined(__APPLE__)
    std::string home = env_str("HOME");
    if (!home.empty()) return (fs::path(home) / "Library" / "Application Support" / "tor_to_me").string();
    return "./tor_to_me_config";
#else
    std::string xdg = env_str("XDG_CONFIG_HOME");
    if (!xdg.empty()) return (fs::path(xdg) / "tor_to_me").string();
    std::string home = env_str("HOME");
    if (!home.empty()) return (fs::path(home) / ".config" / "tor_to_me").string();
    return "./tor_to_me_config";
#endif
}

std::string get_config_file_path() {
    return (fs::path(get_config_dir()) / "config.conf").string();
}

std::string get_state_dir() {
#if defined(_WIN32)
    std::string local = env_str("LOCALAPPDATA");
    if (!local.empty()) return (fs::path(local) / "tor_to_me").string();
    return get_config_dir();
#elif defined(__APPLE__)
    std::string home = env_str("HOME");
    if (!home.empty()) return (fs::path(home) / "Library" / "Caches" / "tor_to_me").string();
    return get_config_dir();
#else
    std::string xdg = env_str("XDG_STATE_HOME");
    if (!xdg.empty()) return (fs::path(xdg) / "tor_to_me").string();
    std::string home = env_str("HOME");
    if (!home.empty()) return (fs::path(home) / ".local" / "state" / "tor_to_me").string();
    return get_config_dir();
#endif
}

std::string get_resume_dir() {
    return (fs::path(get_state_dir()) / "resume").string();
}

bool config_exists() {
    std::error_code ec;
    return fs::exists(get_config_file_path(), ec) && fs::is_regular_file(get_config_file_path(), ec);
}

AppConfig load_app_config() {
    AppConfig cfg;
    cfg.default_download_path = detect_downloads_dir();

    std::ifstream in(get_config_file_path());
    if (!in) return cfg;

    std::string line;
    while (std::getline(in, line)) {
        line = trim_copy(line);
        if (line.empty() || line[0] == '#') continue;
        std::size_t eq = line.find('=');
        if (eq == std::string::npos) continue;

        std::string key = to_lower(trim_copy(line.substr(0, eq)));
        std::string val = trim_copy(line.substr(eq + 1));

        if (key == "default_download_path" && !val.empty()) {
            cfg.default_download_path = expand_user_path(val);
        } else if (key == "default_dlimit_mbps") {
            cfg.default_dlimit_mbps = parse_non_negative_double(val, cfg.default_dlimit_mbps);
        } else if (key == "default_ulimit_mbps") {
            cfg.default_ulimit_mbps = parse_non_negative_double(val, cfg.default_ulimit_mbps);
        } else if (key == "show_peers_default") {
            cfg.show_peers_default = parse_bool(val, cfg.show_peers_default);
        } else if (key == "notify_on_finish") {
            cfg.notify_on_finish = parse_bool(val, cfg.notify_on_finish);
        }
    }
    return cfg;
}

bool save_app_config(const AppConfig& cfg) {
    fs::path cfg_path(get_config_file_path());
    std::error_code ec;
    fs::create_directories(cfg_path.parent_path(), ec);
    if (ec) {
        std::cerr << "Could not create config directory '" << cfg_path.parent_path().string()
                  << "': " << ec.message() << '\n';
        return false;
    }

    std::ofstream out(cfg_path, std::ios::trunc);
    if (!out) {
        std::cerr << "Could not write config file '" << cfg_path.string() << "'.\n";
        return false;
    }

    out << "# tor_to_me configuration\n";
    out << "# Re-run interactive setup anytime with: tor_to_me --setup\n";
    out << "default_download_path=" << cfg.default_download_path << "\n";
    out << std::fixed << std::setprecision(2);
    out << "default_dlimit_mbps=" << cfg.default_dlimit_mbps << "\n";
    out << "default_ulimit_mbps=" << cfg.default_ulimit_mbps << "\n";
    out << "show_peers_default=" << (cfg.show_peers_default ? "true" : "false") << "\n";
    out << "notify_on_finish=" << (cfg.notify_on_finish ? "true" : "false") << "\n";
    return out.good();
}

int mbps_to_bps(double mbps) {
    if (!std::isfinite(mbps) || mbps <= 0.0) return 0;
    double bps = mbps * 125000.0; // 1 Mbps = 1,000,000 bits/s = 125,000 bytes/s
    if (bps > static_cast<double>(std::numeric_limits<int>::max())) {
        return std::numeric_limits<int>::max();
    }
    return static_cast<int>(std::llround(bps));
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
    double mbs = mbps / 8.0;
    oss << " (~" << std::fixed << std::setprecision(2) << mbs << " MB/s)";
    return oss.str();
}
