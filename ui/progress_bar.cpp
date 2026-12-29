#include "progress_bar.hpp"
#include <iomanip>
#include <iostream>
#include <sstream>

namespace ui {

namespace {

const char* RESET  = "\033[0m";
const char* GREEN  = "\033[32m";
const char* YELLOW = "\033[33m";
const char* CYAN   = "\033[36m";
const char* MAGENTA = "\033[35m";
const char* BOLD   = "\033[1m";
const char* DIM    = "\033[2m";

std::string formatSize(long long bytes) {
    if (bytes <= 0) return "0.0 MB";
    const double kb = 1024.0;
    const double mb = kb * 1024.0;
    const double gb = mb * 1024.0;
    std::ostringstream oss;
    oss << std::fixed;
    if (bytes >= static_cast<long long>(gb)) {
        oss << std::setprecision(2) << (static_cast<double>(bytes) / gb) << " GB";
    } else if (bytes >= static_cast<long long>(mb)) {
        oss << std::setprecision(1) << (static_cast<double>(bytes) / mb) << " MB";
    } else {
        oss << std::setprecision(0) << (static_cast<double>(bytes) / kb) << " KB";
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
        oss << std::fixed << std::setprecision(1) << mbps << " Mbps";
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

} // namespace

void renderProgressBar(const DownloadStats& stats) {
    const int barWidth = 40;
    int pos = static_cast<int>(stats.progress_percent * barWidth / 100.0);
    if (pos < 0) pos = 0;
    if (pos > barWidth) pos = barWidth;

    std::ostringstream oss;
    oss << BOLD << CYAN << stats.name << RESET
        << "  " << stateColor(stats.state) << "[" << stats.state << "]" << RESET << "\n";

    oss << "[";
    for (int i = 0; i < barWidth; ++i) {
        if (i < pos) oss << GREEN << '=' << RESET;
        else if (i == pos) oss << '>';
        else oss << ' ';
    }
    oss << "] " << std::setw(5) << std::fixed << std::setprecision(1) << stats.progress_percent << "%  "
        << formatSize(stats.done_bytes) << " / " << formatSize(stats.total_bytes) << "\n";

    oss << GREEN << "↓ " << static_cast<int>(stats.down_kBps) << " kB/s" << RESET
        << "   " << YELLOW << "↑ " << static_cast<int>(stats.up_kBps) << " kB/s" << RESET
        << "   ETA: " << BOLD << formatEta(stats.eta_seconds) << RESET
        << "   Seeds: " << stats.seeders << "  Peers: " << stats.peers
        << "   " << DIM << "(Limit ↓ " << formatLimit(stats.dlimit_bps)
        << " / ↑ " << formatLimit(stats.ulimit_bps) << ")" << RESET << "\n";

    std::cout << oss.str();
}

} // namespace ui
