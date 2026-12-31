#include "display.hpp"
#include "../src/config.h"
#include "../src/terminal_size.h"
#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <vector>

#if defined(_WIN32)
#include <io.h>
#include <stdio.h>
#include <windows.h>
#else
#include <unistd.h>
#endif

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

// Cut text to a display width, so a long line cannot wrap and push the header off screen
std::string fitWidth(const std::string& s, int max_width) {
    const std::size_t limit = static_cast<std::size_t>(std::max(4, max_width));
    if (displayWidth(s) <= limit) return s;
    std::string out;
    std::size_t width = 0;
    for (char c : s) {
        if ((static_cast<unsigned char>(c) & 0xC0) != 0x80 && ++width > limit - 3) break;
        out.push_back(c);
    }
    return out + "...";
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

bool g_in_alt_screen = false;
bool g_win_vt_enabled = false;

void ensureWindowsVirtualTerminal() {
#if defined(_WIN32)
    if (g_win_vt_enabled) return;
    SetConsoleOutputCP(CP_UTF8);
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    if (hOut != INVALID_HANDLE_VALUE) {
        DWORD mode = 0;
        if (GetConsoleMode(hOut, &mode)) {
            mode |= ENABLE_VIRTUAL_TERMINAL_PROCESSING;
            SetConsoleMode(hOut, mode);
        }
    }
    g_win_vt_enabled = true;
#endif
}

} // namespace

bool stdoutIsTty() {
#if defined(_WIN32)
    return _isatty(_fileno(stdout)) != 0;
#else
    return isatty(STDOUT_FILENO) != 0;
#endif
}

void init() {
    ensureWindowsVirtualTerminal();
    if (stdoutIsTty()) {
        std::cout << "\033[2J\033[1;1H";
    }
    std::cout << "\033[36m==================== tor_to_me Torrent Client ====================\033[0m\n" << std::flush;
}

void enterAltScreen() {
    ensureWindowsVirtualTerminal();
    if (g_in_alt_screen || !stdoutIsTty()) return;
    // Switch to alternate screen buffer and hide cursor (zero scrollback clutter & flicker)
    std::cout << "\033[?1049h\033[?25l\033[2J\033[H" << std::flush;
    g_in_alt_screen = true;
    invalidateFrame();
}

void leaveAltScreen() {
    if (!g_in_alt_screen) return;
    std::cout << "\033[?25h\033[?1049l" << std::flush;
    g_in_alt_screen = false;
}

namespace {

std::ostringstream g_frame;
std::streambuf* g_real_output = nullptr; // set while a frame is being collected
std::vector<std::string> g_last_frame;
int g_last_cols = 0;
int g_last_rows = 0;
std::chrono::steady_clock::time_point g_last_full{};

std::vector<std::string> splitLines(const std::string& text) {
    std::vector<std::string> lines;
    std::size_t start = 0;
    while (start < text.size()) {
        std::size_t end = text.find('\n', start);
        if (end == std::string::npos) end = text.size();
        lines.push_back(text.substr(start, end - start));
        start = end + 1;
    }
    return lines;
}

} // namespace

std::string bannerLine(int cols) {
    const std::string title = " tor_to_me Torrent Client ";
    const int width = std::min(cols, progressLineWidth(cols));
    const int fill = std::max(0, width - static_cast<int>(title.size()));
    return "\033[36m" + std::string(static_cast<std::size_t>(fill / 2), '=') + title
         + std::string(static_cast<std::size_t>(fill - fill / 2), '=') + "\033[0m";
}

void beginFrame() {
    if (!g_real_output) {
        g_frame.str("");
        g_real_output = std::cout.rdbuf(g_frame.rdbuf());
    }
    std::cout << "\033[2K" << bannerLine(get_terminal_size().cols) << "\n";
}

void endFrame() {
    if (!g_real_output) return;
    std::cout.rdbuf(g_real_output);
    g_real_output = nullptr;

    const TerminalSize size = get_terminal_size();
    std::vector<std::string> lines = splitLines(g_frame.str());
    // Never write past the bottom, which would scroll the header away
    if (lines.size() > static_cast<std::size_t>(size.rows)) lines.resize(static_cast<std::size_t>(size.rows));

    // Now and then send everything, to repair a screen disturbed from outside
    const auto now = std::chrono::steady_clock::now();
    const bool full = g_last_frame.empty() || size.cols != g_last_cols || size.rows != g_last_rows ||
                      now - g_last_full >= std::chrono::seconds(5);
    std::string out;
    for (std::size_t i = 0; i < lines.size(); ++i) {
        if (!full && i < g_last_frame.size() && lines[i] == g_last_frame[i]) continue;
        out += "\033[" + std::to_string(i + 1) + ";1H" + lines[i];
    }
    if ((full || lines.size() < g_last_frame.size()) && lines.size() < static_cast<std::size_t>(size.rows)) {
        out += "\033[" + std::to_string(lines.size() + 1) + ";1H\033[J";
    }
    if (!out.empty()) {
        // Mode 2026 makes the terminal show the whole update at once; others ignore it
        std::cout << "\033[?2026h" << out << "\033[?2026l" << std::flush;
    }
    if (full) g_last_full = now;
    g_last_frame = std::move(lines);
    g_last_cols = size.cols;
    g_last_rows = size.rows;
}

void invalidateFrame() {
    g_last_frame.clear();
}

void clear() {
    std::cout << "\033[H\033[J";
    std::cout << "\033[36m==================== tor_to_me Torrent Client ====================\033[0m\n";
}

void shutdown() {
    leaveAltScreen();
}

void waitBeforeWindowCloses() {
#if defined(_WIN32)
    // When we are the only process on this console, it closes as soon as we exit
    DWORD pids[2];
    if (GetConsoleProcessList(pids, 2) != 1 || _isatty(_fileno(stdin)) == 0) return;
    std::cout << "\nPress Enter to close this window." << std::flush;
    std::cin.clear();
    std::string line;
    std::getline(std::cin, line);
#endif
}

bool promptLegalNotice() {
    std::cout << "\n";
    drawBox("Before you start", {
        "tor_to_me is a general-purpose BitTorrent client.",
        "",
        "• Only download files you own or have permission to share.",
        "• You also UPLOAD to other people while downloading, and",
        "  afterwards until you stop seeding.",
        "• Your IP address is visible to them. This is not Tor or a VPN.",
        "• You are responsible for how you use this software.",
        "",
        "Full notice: see \"Legal Notice & Disclaimer\" in the README."
    });

    while (true) {
        std::cout << "Type 'yes' to accept, or 'q' to quit.\n"
                  << BOLD << GREEN << "› " << RESET << std::flush;
        std::string input;
        if (!std::getline(std::cin, input)) return false;
        input = trim(std::move(input));
        std::transform(input.begin(), input.end(), input.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (input == "yes") return true;
        if (input == "q" || input == "quit" || input == "exit" || input == "n" || input == "no") {
            return false;
        }
    }
}

std::string promptTorrentSource() {
    while (true) {
        std::cout << "\n";
        drawBox("Step 1/2 · Magnet Link or .torrent File", {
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
    std::string title = show_step ? "Step 2/2 · Download Location" : "Download Location";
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

void showPeers(const std::vector<PeerInfo>& peers, int max_rows) {
    if (peers.empty()) {
        std::cout << "\033[2K\n\033[2KActive Peers: waiting for peers...\n";
        return;
    }
    renderPeerTable(peers, max_rows);
}

void showEventLog(const std::deque<std::string>& events, int max_items) {
    if (events.empty() || max_items <= 0) return;
    std::cout << "\033[2K\n\033[2K" << DIM << "Recent events:" << RESET << "\n";
    std::size_t start = (events.size() > static_cast<std::size_t>(max_items))
                            ? (events.size() - static_cast<std::size_t>(max_items))
                            : 0;
    for (std::size_t i = start; i < events.size(); ++i) {
        std::cout << "\033[2K" << DIM << "  • " << fitWidth(events[i], get_terminal_size().cols - 5) << RESET << "\n";
    }
}

void printSummary(const TransferSummary& s) {
    std::cout << "\n\033[36m=== Download Summary ===\033[0m\n";
    std::cout << "File: " << s.name << "\n";
    std::cout << "Downloaded: " << formatBytes(s.done_bytes) << " of " << formatBytes(s.total_bytes) << "\n";
    std::cout << "Uploaded: " << formatBytes(s.uploaded_bytes) << "\n";
    std::cout << "Download time: " << s.download_seconds << " s\n";
    if (s.download_seconds > 0) {
        std::cout << "Average speed: "
                  << formatBytes(s.done_bytes / s.download_seconds) << "/s\n";
    }
    std::cout << "\033[32m=========================\033[0m\n";
}

} // namespace ui
