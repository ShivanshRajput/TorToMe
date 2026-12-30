#include "progress_bar.hpp"
#include "../src/terminal_size.h"

#include <algorithm>
#include <iomanip>
#include <iostream>
#include <sstream>

namespace ui {

namespace {

const char* RESET   = "\033[0m";
const char* GREEN   = "\033[32m";
const char* YELLOW  = "\033[33m";
const char* CYAN    = "\033[36m";
const char* MAGENTA = "\033[35m";
const char* BOLD    = "\033[1m";
const char* DIM     = "\033[2m";

std::string repeatStr(const std::string& ch, int count) {
    std::string out;
    if (count <= 0) return out;
    out.reserve(ch.size() * static_cast<std::size_t>(count));
    for (int i = 0; i < count; ++i) out += ch;
    return out;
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
        oss << h << "h " << std::setw(2) << std::setfill('0') << m << "m";
    } else if (m > 0) {
        oss << m << "m " << std::setw(2) << std::setfill('0') << s << "s";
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

// Same height as the download view (9 lines), so the layout below it does not move
static void renderSeedingView(const DownloadStats& stats, int cols) {
    const bool paused = (stats.state == "Paused");
    std::string title = sanitizeTitle(stats.name, static_cast<std::size_t>(std::max(24, cols - 20)));
    double ratio = stats.done_bytes > 0
        ? static_cast<double>(stats.uploaded_bytes) / static_cast<double>(stats.done_bytes) : 0.0;

    std::ostringstream oss;
    oss << "\033[2K\n";
    oss << "\033[2K" << BOLD << CYAN << title << RESET << "   "
        << (paused ? YELLOW : CYAN) << (paused ? "[Seeding paused]" : "[Seeding]") << RESET << "\n";
    oss << "\033[2K\n";
    oss << "\033[2K" << BOLD << GREEN << "✔ Download complete (" << formatSize(stats.done_bytes) << ")" << RESET << "\n";
    oss << "\033[2K" << BOLD << YELLOW
        << (paused ? "‖ Sharing is paused. Press p to continue, or q to exit."
                   : "↑ Still sharing it with others. Press q to stop seeding and exit.")
        << RESET << "\n";
    oss << "\033[2K\n";
    oss << "\033[2K  " << DIM << "Uploaded   : " << RESET << formatSize(stats.uploaded_bytes)
        << DIM << "  (ratio " << std::fixed << std::setprecision(2) << ratio << ")" << RESET << "\n";
    oss << "\033[2K  " << DIM << "Speed      : " << RESET
        << YELLOW << "↑ " << std::left << std::setw(12) << formatRate(stats.up_kBps) << RESET
        << DIM << "Limit: ↑ " << formatLimit(stats.ulimit_bps) << RESET << "\n";
    oss << "\033[2K  " << DIM << "Seeding for: " << RESET << std::left << std::setw(14)
        << formatEta(static_cast<int>(stats.seeding_seconds))
        << DIM << "Peers: " << RESET << stats.peers << "\n";
    std::cout << oss.str() << std::flush;
}

void renderProgressBar(const DownloadStats& stats) {
    int cols = get_terminal_size().cols;
    if (stats.seeding) {
        renderSeedingView(stats, cols);
        return;
    }
    double pct = std::clamp(stats.progress_percent, 0.0, 100.0);

    // Wide, uncluttered bar: scales up to 80 columns wide (reserves room for "[...]  100.0%")
    int barWidth = std::clamp(cols - 12, 30, 80);
    int filled = std::clamp(static_cast<int>((pct * static_cast<double>(barWidth)) / 100.0), 0, barWidth);
    int remaining = barWidth - filled;

    std::size_t max_title = static_cast<std::size_t>(std::max(24, cols - static_cast<int>(stats.state.size()) - 6));
    std::string title = sanitizeTitle(stats.name, max_title);
    std::string size_str = formatSize(stats.done_bytes) + " / " + formatSize(stats.total_bytes);

    std::ostringstream oss;
    oss << "\033[2K\n";
    oss << "\033[2K" << BOLD << CYAN << title << RESET
        << "   " << stateColor(stats.state) << "[" << stats.state << "]" << RESET << "\n";
    oss << "\033[2K\n";

    oss << "\033[2K[";
    if (filled > 0) {
        oss << GREEN << repeatStr("━", filled) << RESET;
    }
    if (remaining > 0) {
        oss << DIM << repeatStr("─", remaining) << RESET;
    }
    oss << "]  " << BOLD << std::setw(5) << std::fixed << std::setprecision(1) << pct << "%" << RESET << "\n";
    oss << "\033[2K\n";

    oss << "\033[2K  " << DIM << "Downloaded : " << RESET << size_str << "\n";
    oss << "\033[2K  " << DIM << "Speed      : " << RESET
        << GREEN << "↓ " << std::left << std::setw(12) << formatRate(stats.down_kBps) << RESET
        << YELLOW << "↑ " << formatRate(stats.up_kBps) << RESET << "\n";
    oss << "\033[2K  " << DIM << "ETA        : " << RESET
        << BOLD << std::left << std::setw(14) << formatEta(stats.eta_seconds) << RESET
        << DIM << "Seeds: " << RESET << std::left << std::setw(7) << stats.seeders
        << DIM << "Peers: " << RESET << stats.peers << "\n";
    oss << "\033[2K  " << DIM << "Limit      : "
        << "↓ " << std::left << std::setw(12) << formatLimit(stats.dlimit_bps)
        << "↑ " << formatLimit(stats.ulimit_bps) << RESET << "\n";

    std::cout << oss.str() << std::flush;
}

} // namespace ui
