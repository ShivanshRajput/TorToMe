#ifndef UI_DISPLAY_HPP
#define UI_DISPLAY_HPP

#include "progress_bar.hpp"
#include "peer_table.hpp"
#include <chrono>
#include <deque>
#include <string>
#include <vector>

namespace ui {

// What to print when a completed torrent is closed
struct TransferSummary {
    std::string name;
    long long done_bytes = 0;
    long long total_bytes = 0;
    long long uploaded_bytes = 0;
    long long download_seconds = 0;
};

// True if output goes to a terminal rather than a file or another program
bool stdoutIsTty();

// lifecycle
void init();
void enterAltScreen();
void leaveAltScreen();
// The title line, as wide as the progress bar line and piece map below it
std::string bannerLine(int cols);
// Everything printed between beginFrame() and endFrame() is collected, and only the
// lines that differ from the previous frame are sent to the terminal.
void beginFrame();
void endFrame();
// Call after anything else has drawn on the screen: the next frame is sent in full
void invalidateFrame();
void clear();
void shutdown();
// Windows only: if the app was opened by double-click, wait for Enter so the
// window does not close before the result can be read. Does nothing elsewhere.
void waitBeforeWindowCloses();

// interactive boxed prompts
// First-run legal notice; returns true only if the user types "yes"
bool promptLegalNotice();
std::string promptTorrentSource();
std::string promptDownloadPath(const std::string& default_path,
                               long long free_space_bytes = -1,
                               bool show_step = true);
// Warn when torrent exceeds free disk space (returns true to continue anyway)
bool confirmInsufficientSpace(const std::string& torrent_name,
                              long long required_bytes,
                              long long available_bytes,
                              const std::string& save_path);

// displays
void showDownloadStatus(const DownloadStats& stats);

void showPeers(const std::vector<PeerInfo>& peers, int max_rows = 20);
void showEventLog(const std::deque<std::string>& events, int max_items = 4);

// print final summary
void printSummary(const TransferSummary& s);

} // namespace ui

#endif // UI_DISPLAY_HPP
