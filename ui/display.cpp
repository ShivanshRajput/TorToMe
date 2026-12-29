#include "display.hpp"
#include "../src/config.h"
#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <vector>

namespace ui {

namespace {

const char* RESET  = "\033[0m";
const char* BOLD   = "\033[1m";
const char* DIM    = "\033[2m";
const char* RED    = "\033[31m";
const char* GREEN  = "\033[32m";
const char* CYAN   = "\033[36m";

std::string trim(std::string s) {
    auto not_space = [](unsigned char ch) { return !std::isspace(ch); };
    s.erase(s.begin(), std::find_if(s.begin(), s.end(), not_space));
    s.erase(std::find_if(s.rbegin(), s.rend(), not_space).base(), s.end());
    return s;
}

std::string stripQuotes(std::string s) {
    s = trim(std::move(s));
    if (s.size() >= 2 &&
        ((s.front() == '"' && s.back() == '"') ||
         (s.front() == '\'' && s.back() == '\''))) {
        s = trim(s.substr(1, s.size() - 2));
    }
    return s;
}

std::string formatBytes(long long bytes) {
    if (bytes < 0) return "unknown";
    const double kb = 1024.0;
    const double mb = kb * 1024.0;
    const double gb = mb * 1024.0;
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(1);
    if (bytes >= static_cast<long long>(gb)) {
        oss << (static_cast<double>(bytes) / gb) << " GB";
    } else if (bytes >= static_cast<long long>(mb)) {
        oss << (static_cast<double>(bytes) / mb) << " MB";
    } else {
        oss << (static_cast<double>(bytes) / kb) << " KB";
    }
    return oss.str();
}

std::size_t displayWidth(const std::string& s) {
    std::size_t width = 0;
    for (unsigned char c : s) {
        // Count UTF-8 leading bytes (skip continuation bytes 10xxxxxx)
        if ((c & 0xC0) != 0x80) ++width;
    }
    return width;
}

void drawBox(const std::string& title, const std::vector<std::string>& lines) {
    std::size_t inner_width = 62;
    inner_width = std::max(inner_width, displayWidth(title) + 4);
    for (const auto& line : lines) {
        inner_width = std::max(inner_width, displayWidth(line));
    }

    auto repeat = [](const std::string& ch, std::size_t n) {
        std::string out;
        out.reserve(ch.size() * n);
        for (std::size_t i = 0; i < n; ++i) out += ch;
        return out;
    };

    // Top border with embedded title
    std::string prefix = "─ " + title + " ";
    std::size_t title_display_len = displayWidth(prefix);
    std::size_t remaining = (inner_width + 2 > title_display_len) ? (inner_width + 2 - title_display_len) : 0;

    std::cout << CYAN << "┌" << RESET
              << BOLD << CYAN << prefix << RESET
              << CYAN << repeat("─", remaining) << "┐" << RESET << "\n";

    for (const auto& line : lines) {
        std::size_t pad = inner_width - displayWidth(line);
        std::cout << CYAN << "│" << RESET << " "
                  << line << std::string(pad, ' ')
                  << " " << CYAN << "│" << RESET << "\n";
    }

    std::cout << CYAN << "└" << repeat("─", inner_width + 2) << "┘" << RESET << "\n";
}

} // namespace

void init() {
    // clear screen and print header
    std::cout << "\033[2J\033[1;1H";
    std::cout << "\033[36m==================== tor_to_me Torrent Client ====================\033[0m\n";
}

void clear() {
    // Move cursor to home and clear to end — less flicker than full clear on some terminals
    std::cout << "\033[H\033[J";
    std::cout << "\033[36m==================== tor_to_me Torrent Client ====================\033[0m\n";
}

void shutdown() {
    // nothing fancy for now
}

namespace {

bool promptMbpsValue(const std::string& title,
                     const std::vector<std::string>& lines,
                     double current_mbps,
                     double& out_mbps) {
    while (true) {
        std::cout << "\n";
        drawBox(title, lines);
        std::cout << DIM << "(type 'q' to cancel)" << RESET << "\n";
        std::cout << BOLD << GREEN << "› " << RESET << std::flush;

        std::string input;
        if (!std::getline(std::cin, input)) {
            return false;
        }
        input = trim(std::move(input));
        std::string lower = input;
        std::transform(lower.begin(), lower.end(), lower.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

        if (lower == "q" || lower == "quit" || lower == "exit") {
            return false;
        }
        if (input.empty()) {
            out_mbps = current_mbps;
            return true;
        }

        try {
            std::size_t idx = 0;
            double val = std::stod(input, &idx);
            if (idx == input.size() && std::isfinite(val) && val >= 0.0) {
                out_mbps = val;
                return true;
            }
        } catch (...) {
        }

        std::cout << RED << "  Enter 0 for unlimited or a positive number in Mbps (e.g. 20 or 2.5)." << RESET << "\n";
    }
}

} // namespace

bool promptFirstRunSetup(std::string& default_path,
                         double& default_dlimit_mbps,
                         double& default_ulimit_mbps,
                         const std::string& config_file_path) {
    std::cout << "\n";
    drawBox("First-Time Setup · tor_to_me", {
        "Save your default download folder and speed limits once.",
        "Config file: " + config_file_path,
        "Run 'tor_to_me --setup' anytime to change these."
    });

    // Default download path
    long long free_bytes = get_free_space_bytes(default_path);
    std::string path_line = "  " + default_path;
    if (free_bytes >= 0) {
        path_line += "  (" + formatBytes(free_bytes) + " free)";
    }
    std::cout << "\n";
    drawBox("Setup 1/3 · Default Download Folder", {
        "Detected folder:",
        path_line,
        "Press Enter to keep, or paste a custom folder path."
    });
    std::cout << DIM << "(type 'q' to cancel)" << RESET << "\n";
    std::cout << BOLD << GREEN << "› " << RESET << std::flush;

    std::string path_input;
    if (!std::getline(std::cin, path_input)) return false;
    path_input = trim(std::move(path_input));
    std::string lower_path = path_input;
    std::transform(lower_path.begin(), lower_path.end(), lower_path.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (lower_path == "q" || lower_path == "quit" || lower_path == "exit") return false;
    if (!path_input.empty()) {
        default_path = expand_user_path(path_input);
    }

    // Default download speed limit (Mbps)
    std::ostringstream dl_cur;
    if (default_dlimit_mbps <= 0.0) {
        dl_cur << "unlimited (0)";
    } else {
        dl_cur << std::fixed << std::setprecision(2) << default_dlimit_mbps << " Mbps";
    }
    if (!promptMbpsValue(
            "Setup 2/3 · Default Download Speed Limit (Mbps)",
            {
                "Current: " + dl_cur.str() + "  (note: 8 Mbps ≈ 1 MB/s)",
                "Press Enter to keep, or type 0 for unlimited / a value in Mbps."
            },
            default_dlimit_mbps,
            default_dlimit_mbps)) {
        return false;
    }

    // Default upload speed limit (Mbps)
    std::ostringstream ul_cur;
    if (default_ulimit_mbps <= 0.0) {
        ul_cur << "unlimited (0)";
    } else {
        ul_cur << std::fixed << std::setprecision(2) << default_ulimit_mbps << " Mbps";
    }
    if (!promptMbpsValue(
            "Setup 3/3 · Default Upload Speed Limit (Mbps)",
            {
                "Current: " + ul_cur.str() + "  (note: 8 Mbps ≈ 1 MB/s)",
                "Press Enter to keep, or type 0 for unlimited / a value in Mbps."
            },
            default_ulimit_mbps,
            default_ulimit_mbps)) {
        return false;
    }

    return true;
}

std::string promptTorrentSource() {
    while (true) {
        std::cout << "\n";
        drawBox("Step 1/3 · Magnet Link or .torrent File", {
            "Paste a magnet link (magnet:?xt=...) or a .torrent file path.",
            "Tip: you can drag and drop a .torrent file into the terminal.",
            "Type 'q' and press Enter to quit."
        });

        std::cout << BOLD << GREEN << "› " << RESET << std::flush;
        std::string input;
        if (!std::getline(std::cin, input)) {
            return "";
        }

        std::string trimmed = trim(std::move(input));
        std::string lower = trimmed;
        std::transform(lower.begin(), lower.end(), lower.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (lower == "q" || lower == "quit" || lower == "exit") {
            return "";
        }

        std::string stripped = stripQuotes(trimmed);
        if (stripped.rfind("magnet:?", 0) == 0) {
            return stripped;
        }

        std::string expanded = expand_user_path(trimmed);
        if (is_existing_torrent_file(expanded)) {
            return expanded;
        }

        std::cout << RED << "  Enter a magnet link (starting with \"magnet:?\") or an existing .torrent file path." << RESET << "\n";
    }
}

std::string promptDownloadPath(const std::string& default_path,
                               long long free_space_bytes,
                               bool show_step) {
    std::string title = show_step ? "Step 2/3 · Download Location" : "Download Location";
    std::string default_line = "  " + default_path;
    if (free_space_bytes >= 0) {
        default_line += "  (" + formatBytes(free_space_bytes) + " free)";
    }

    std::cout << "\n";
    drawBox(title, {
        "Default download folder:",
        default_line,
        "Press Enter for default, or paste a custom folder path."
    });

    std::cout << DIM << "(type 'q' to quit)" << RESET << "\n";
    std::cout << BOLD << GREEN << "› " << RESET << std::flush;

    std::string input;
    if (!std::getline(std::cin, input)) {
        return "";
    }

    std::string expanded = expand_user_path(input);
    std::string lower = expanded;
    std::transform(lower.begin(), lower.end(), lower.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (lower == "q" || lower == "quit" || lower == "exit") {
        return "";
    }

    return expanded.empty() ? default_path : expanded;
}

int promptShowPeers(bool show_step, bool default_yes) {
    std::string title = show_step ? "Step 3/3 · Live Peer List" : "Live Peer List";
    std::string hint = default_yes
        ? "Show the live peer table during download? [Y/n]"
        : "Show the live peer table during download? [y/N]";
    std::string sub = default_yes
        ? "Press Enter for Yes (default), or type 'n' to hide."
        : "Press Enter for No (default), or type 'y' to show.";

    while (true) {
        std::cout << "\n";
        drawBox(title, {hint, sub});

        std::cout << DIM << "(type 'q' to quit)" << RESET << "\n";
        std::cout << BOLD << GREEN << "› " << RESET << std::flush;

        std::string input;
        if (!std::getline(std::cin, input)) {
            return -1;
        }

        input = trim(std::move(input));
        std::transform(input.begin(), input.end(), input.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

        if (input.empty()) {
            return default_yes ? 1 : 0;
        }
        if (input == "y" || input == "yes") {
            return 1;
        }
        if (input == "n" || input == "no") {
            return 0;
        }
        if (input == "q" || input == "quit" || input == "exit") {
            return -1;
        }

        std::cout << RED << "  Please press Enter, type 'y' (Yes), 'n' (No), or 'q' to quit." << RESET << "\n";
    }
}

bool confirmInsufficientSpace(const std::string& torrent_name,
                              long long required_bytes,
                              long long available_bytes,
                              const std::string& save_path) {
    std::cout << "\n";
    drawBox("Warning · Low Disk Space", {
        "Torrent:   " + torrent_name,
        "Folder:    " + save_path,
        "Required:  " + formatBytes(required_bytes),
        "Available: " + formatBytes(available_bytes),
        "Continue downloading anyway? [y/N]"
    });
    std::cout << BOLD << GREEN << "› " << RESET << std::flush;
    std::string input;
    if (!std::getline(std::cin, input)) return false;
    input = trim(std::move(input));
    std::transform(input.begin(), input.end(), input.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return input == "y" || input == "yes";
}

void showDownloadStatus(const DownloadStats& stats) {
    renderProgressBar(stats);
}

void showPeers(const std::vector<PeerInfo>& peers, int total_peers, bool table_enabled) {
    if (!table_enabled) {
        std::cout << "\nPeers: " << (total_peers >= 0 ? total_peers : 0) << " (peer table hidden)\n";
        return;
    }
    if (peers.empty()) {
        std::cout << "\nActive Peers: waiting for peers...\n";
        return;
    }
    renderPeerTable(peers);
}

void showEventLog(const std::deque<std::string>& events) {
    if (events.empty()) return;
    std::cout << "\n" << DIM << "Recent events:" << RESET << "\n";
    for (const auto& ev : events) {
        std::cout << DIM << "  • " << ev << RESET << "\n";
    }
}

void printSummary(const std::string& name, const SpeedSample& s, std::chrono::steady_clock::time_point start) {
    auto end = std::chrono::steady_clock::now();
    auto elapsed_s = std::chrono::duration_cast<std::chrono::seconds>(end - start).count();
    std::cout << "\n\033[36m=== Download Summary ===\033[0m\n";
    std::cout << "File: " << name << "\n";
    std::cout << "Size: " << std::fixed << std::setprecision(2) << (double)s.total_bytes / (1024.0*1024.0) << " MB\n";
    std::cout << "Downloaded: " << std::fixed << std::setprecision(2) << (double)s.done_bytes / (1024.0*1024.0) << " MB\n";
    std::cout << "Time: " << elapsed_s << " s\n";
    if (elapsed_s > 0) {
        double avg = (double)s.done_bytes / (double)elapsed_s;
        std::cout << "Average speed: " << std::fixed << std::setprecision(2) << avg / 1024.0 << " kB/s\n";
    }
    std::cout << "\033[32m=========================\033[0m\n";
}

} // namespace ui
