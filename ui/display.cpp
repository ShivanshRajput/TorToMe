#include "display.hpp"
#include <algorithm>
#include <cctype>
#include <chrono>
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
    std::cout << "\033[36m==================== TorToMe Torrent Client ====================\033[0m\n";
}

void clear() {
    // Move cursor to home and clear to end — less flicker than full clear on some terminals
    std::cout << "\033[H\033[J";
    std::cout << "\033[36m==================== TorToMe Torrent Client ====================\033[0m\n";
}

void shutdown() {
    // nothing fancy for now
}

std::string promptMagnetLink() {
    while (true) {
        std::cout << "\n";
        drawBox("Step 1/3 · Magnet Link", {
            "Paste your magnet link (magnet:?xt=...) below.",
            "Type 'q' and press Enter to quit."
        });

        std::cout << BOLD << GREEN << "› " << RESET << std::flush;
        std::string input;
        if (!std::getline(std::cin, input)) {
            return "";
        }

        input = stripQuotes(std::move(input));
        if (input == "q" || input == "Q" || input == "quit" || input == "exit") {
            return "";
        }

        if (input.rfind("magnet:?", 0) == 0) {
            return input;
        }

        std::cout << RED << "  Invalid magnet link. It should start with \"magnet:?\"." << RESET << "\n";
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
        "Detected Downloads folder:",
        default_line,
        "Press Enter for default, or paste a custom folder path."
    });

    std::cout << DIM << "(type 'q' to quit)" << RESET << "\n";
    std::cout << BOLD << GREEN << "› " << RESET << std::flush;

    std::string input;
    if (!std::getline(std::cin, input)) {
        return "";
    }

    input = stripQuotes(std::move(input));
    if (input == "q" || input == "Q" || input == "quit" || input == "exit") {
        return "";
    }

    return input.empty() ? default_path : input;
}

int promptShowPeers(bool show_step) {
    std::string title = show_step ? "Step 3/3 · Live Peer List" : "Live Peer List";
    while (true) {
        std::cout << "\n";
        drawBox(title, {
            "Show the live peer table during download? [Y/n]",
            "Press Enter for Yes (default), or type 'n' to hide."
        });

        std::cout << DIM << "(type 'q' to quit)" << RESET << "\n";
        std::cout << BOLD << GREEN << "› " << RESET << std::flush;

        std::string input;
        if (!std::getline(std::cin, input)) {
            return -1;
        }

        input = trim(std::move(input));
        std::transform(input.begin(), input.end(), input.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

        if (input.empty() || input == "y" || input == "yes") {
            return 1;
        }
        if (input == "n" || input == "no") {
            return 0;
        }
        if (input == "q" || input == "quit" || input == "exit") {
            return -1;
        }

        std::cout << RED << "  Please press Enter (Yes), type 'n' (No), or 'q' to quit." << RESET << "\n";
    }
}

void showDownloadStatus(const std::string& name,
                        double progress_percent,
                        double downloaded_MB,
                        double total_MB,
                        double down_kBps,
                        double up_kBps) {
    // delegate to progress_bar renderer
    renderProgressBar(name, progress_percent, downloaded_MB, total_MB, down_kBps, up_kBps);
}

void showPeers(const std::vector<PeerInfo>& peers, int total_peers, bool table_enabled) {
    if (!table_enabled) {
        std::cout << "\nPeers: " << (total_peers >= 0 ? total_peers : 0) << " (peer table hidden)\n\n";
        return;
    }
    if (peers.empty()) {
        std::cout << "\nActive Peers: waiting for peers...\n\n";
        return;
    }
    renderPeerTable(peers);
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
