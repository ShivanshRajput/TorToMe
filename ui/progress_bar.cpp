#include "progress_bar.hpp"

#include <algorithm>
#include <iomanip>
#include <iostream>
#include <sstream>

#if !defined(_WIN32)
#include <sys/ioctl.h>
#include <unistd.h>
#endif

namespace ui {

namespace {

const char* RESET   = "\033[0m";
const char* GREEN   = "\033[32m";
const char* YELLOW  = "\033[33m";
const char* CYAN    = "\033[36m";
const char* MAGENTA = "\033[35m";
const char* BOLD    = "\033[1m";
const char* DIM     = "\033[2m";

int terminalColumns() {
#if !defined(_WIN32)
    winsize ws{};
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 20) {
        return static_cast<int>(ws.ws_col);
    }
#endif
    return 80;
}

std::string formatSize(long long bytes) {
    if (bytes <= 0) return "0 B";
    const double kb = 1024.0;
    const double mb = kb * 1024.0;
    const double gb = mb * 1024.0;
    std::ostringstream oss;
    oss << std::fixed;
    if (bytes >= static_cast<long long>(gb)) {
        oss << std::setprecision(2) << (static_cast<double>(bytes) / gb) << " GB";
    } else if (bytes >= static_cast<long long>(mb)) {
        oss << std::setprecision(1) << (static_cast<double>(bytes) / mb) << " MB";
    } else if (bytes >= static_cast<long long>(kb)) {
        oss << std::setprecision(0) << (static_cast<double>(bytes) / kb) << " KB";
    } else {
        oss << bytes << " B";
    }
    return oss.str();
}

std::string formatRate(double kBps) {
    std::ostringstream oss;
    if (kBps >= 1024.0) {
        oss << std::fixed << std::setprecision(1) << (kBps / 1024.0) << " MB/s";
    } else {
        oss << static_cast<int>(kBps) << " kB/s";
    }
    return oss.str();
}

std::string formatEta(int seconds) {
    if (seconds < 0) return "--";
    int h = seconds / 3600;
    int m = (seconds % 3600) / 60;
    int s = seconds % 60;
    std::ostringstream oss;
    if (h > 0) {
        oss << h << "h" << std::setw(2) << std::setfill('0') << m << "m";
    } else if (m > 0) {
        oss << m << "m" << std::setw(2) << std::setfill('0') << s << "s";
    } else {
        oss << s << "s";
    }
    return oss.str();
}

std::string formatLimit(int bps) {
    if (bps <= 0) return "unlimited";
    double mbps = (static_cast<double>(bps) * 8.0) / 1000000.0;
    std::ostringstream oss;
    if (mbps >= 1.0) {
        oss << std::fixed << std::setprecision(0) << mbps << " Mbps";
    } else {
        oss << (bps / 1024) << " kB/s";
    }
    return oss.str();
}

const char* stateColor(const std::string& state) {
    if (state == "Downloading") return GREEN;
    if (state == "Paused") return YELLOW;
    if (state == "Seeding" || state == "Finished") return CYAN;
    return MAGENTA;
}

std::string sanitizeTitle(std::string s, std::size_t max_len) {
    for (char& c : s) {
        if (c == '\n' || c == '\r' || c == '\t') c = ' ';
    }
    if (s.size() > max_len && max_len > 3) {
        return s.substr(0, max_len - 3) + "...";
    }
    return s;
}

} // namespace

void renderProgressBar(const DownloadStats& stats) {
    int cols = terminalColumns();
    std::string size_str = formatSize(stats.done_bytes) + " / " + formatSize(stats.total_bytes);
    double pct = std::clamp(stats.progress_percent, 0.0, 100.0);

    // Reserve room for "[...]" + " 100.0%  " + size string
    int overhead = 2 + 9 + static_cast<int>(size_str.size()) + 2;
    int barWidth = std::clamp(cols - overhead, 15, 42);
    int filled = static_cast<int>((pct * static_cast<double>(barWidth)) / 100.0);
    filled = std::clamp(filled, 0, barWidth);

    // Build clean single-pass bar (no per-character ANSI reset spam)
    std::string bar_filled(static_cast<std::size_t>(filled), '=');
    bool show_tip = (filled < barWidth);
    int empty_count = barWidth - filled - (show_tip ? 1 : 0);
    std::string bar_empty(static_cast<std::size_t>(std::max(0, empty_count)), ' ');

    std::size_t max_title = static_cast<std::size_t>(std::max(20, cols - static_cast<int>(stats.state.size()) - 6));
    std::string title = sanitizeTitle(stats.name, max_title);

    std::ostringstream oss;
    oss << "\033[2K" << BOLD << CYAN << title << RESET
        << "  " << stateColor(stats.state) << "[" << stats.state << "]" << RESET << "\n";

    oss << "\033[2K[";
    if (filled > 0) {
        oss << GREEN << bar_filled << RESET;
    }
    if (show_tip) {
        oss << BOLD << '>' << RESET;
    }
    oss << bar_empty << "] "
        << std::setw(5) << std::fixed << std::setprecision(1) << pct << "%  "
        << size_str << "\n";

    oss << "\033[2K"
        << GREEN << "↓ " << formatRate(stats.down_kBps) << RESET
        << "  " << YELLOW << "↑ " << formatRate(stats.up_kBps) << RESET
        << "  ETA " << BOLD << formatEta(stats.eta_seconds) << RESET
        << "  S:" << stats.seeders << " P:" << stats.peers
        << "  " << DIM << "Lim: ↓" << formatLimit(stats.dlimit_bps)
        << " / ↑" << formatLimit(stats.ulimit_bps) << RESET << "\n";

    std::cout << oss.str() << std::flush;
}

} // namespace ui
