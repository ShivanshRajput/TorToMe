#ifndef UI_DISPLAY_HPP
#define UI_DISPLAY_HPP

#include "progress_bar.hpp"
#include "peer_table.hpp"
#include <string>
#include <vector>
#include <chrono>

namespace ui {

// Speed sample used for summary printing
struct SpeedSample {
    int down_kBps = 0;
    int up_kBps = 0;
    int peers = 0;
    long long done_bytes = 0;
    long long total_bytes = 0;
};

// lifecycle
void init();
void clear();
void shutdown();

// interactive boxed prompts
std::string promptTorrentSource();
std::string promptDownloadPath(const std::string& default_path,
                               long long free_space_bytes = -1,
                               bool show_step = true);
// Returns 1 = yes, 0 = no, -1 = cancelled
int promptShowPeers(bool show_step = true, bool default_yes = true);
// First-run setup prompts (returns false if cancelled)
bool promptFirstRunSetup(std::string& default_path,
                         double& default_dlimit_mbps,
                         double& default_ulimit_mbps,
                         const std::string& config_file_path);

// displays
void showDownloadStatus(const std::string& name,
                        double progress_percent,
                        double downloaded_MB,
                        double total_MB,
                        double down_kBps,
                        double up_kBps);

void showPeers(const std::vector<PeerInfo>& peers, int total_peers = -1, bool table_enabled = true);

// print final summary
void printSummary(const std::string& name, const SpeedSample& s, std::chrono::steady_clock::time_point start);

} // namespace ui

#endif // UI_DISPLAY_HPP
