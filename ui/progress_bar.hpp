#ifndef UI_PROGRESS_BAR_HPP
#define UI_PROGRESS_BAR_HPP

#include <algorithm>
#include <string>

namespace ui {

struct DownloadStats {
    std::string name = "(unknown)";
    std::string state = "Fetching metadata";
    double progress_percent = 0.0; // 0..100
    long long done_bytes = 0;
    long long total_bytes = 0;
    double down_kBps = 0.0;
    double up_kBps = 0.0;
    int eta_seconds = -1; // -1 = unknown / stalled
    int seeders = 0;
    int peers = 0;
    int dlimit_bps = 0;   // 0 = unlimited
    int ulimit_bps = 0;   // 0 = unlimited
    bool seeding = false; // finished and sharing: shows the seeding view
    long long uploaded_bytes = 0;
    long long seeding_seconds = 0;
};

// The bar grows with the window, up to 80 characters
inline int progressBarWidth(int cols) { return std::clamp(cols - 12, 30, 80); }
// Full width of the bar line, "[...]  100.0%", so other parts can line up with it
inline int progressLineWidth(int cols) { return progressBarWidth(cols) + 10; }

// Render progress bar with real state, ETA, seeders/peers, and active limits.
void renderProgressBar(const DownloadStats& stats);

} // namespace ui

#endif // UI_PROGRESS_BAR_HPP
