// Shows the app's piece map with made-up data.
//   piece_map_demo                          interactive
//   piece_map_demo --still TORRENT PERCENT  print one 80x24 frame
#include "../src/terminal_input.h"
#include "../src/terminal_size.h"
#include "../ui/display.hpp"
#include "../ui/piece_map.hpp"
#include "../ui/progress_bar.hpp"

#include <algorithm>
#include <chrono>
#include <csignal>
#include <iostream>
#include <random>
#include <string>
#include <vector>

namespace {

struct Torrent { const char* name; int pieces; bool skipped_file; };
const Torrent kTorrents[] = {{"Big Buck Bunny (1055 pieces)", 1055, false},
                             {"Small (120 pieces)", 120, false},
                             {"Tiny (9 pieces)", 9, false},
                             {"Huge (12000 pieces)", 12000, false},
                             {"With a skipped file", 1055, true}};
constexpr std::size_t kTorrentCount = sizeof(kTorrents) / sizeof(kTorrents[0]);

// Pieces arrive in short streaks with many requested at once, as seen in real downloads
std::vector<ui::MapPiece> simulate(const Torrent& t, double done) {
    const auto n = static_cast<std::size_t>(t.pieces);
    std::mt19937 rng(11);
    std::vector<std::vector<std::size_t>> streaks;
    for (std::size_t i = 0; i < n;) {
        std::size_t len = std::min<std::size_t>(n - i, 1 + rng() % 9);
        streaks.emplace_back();
        for (std::size_t k = 0; k < len; ++k) streaks.back().push_back(i++);
    }
    std::shuffle(streaks.begin(), streaks.end(), rng);
    std::vector<std::size_t> order;
    for (const auto& s : streaks) order.insert(order.end(), s.begin(), s.end());

    std::vector<ui::MapPiece> pieces(n);
    const double window = std::max(2.0, std::min(static_cast<double>(n) * 0.08, 90.0)); // pieces in flight
    const double front = done * (static_cast<double>(n) + window);
    for (std::size_t i = 0; i < n; ++i) {
        ui::MapPiece& p = pieces[order[i]];
        p.filled = std::clamp((front - static_cast<double>(i)) / window, 0.0, 1.0);
        p.arriving = p.filled > 0.0 && p.filled < 1.0;
        p.rare = p.filled <= 0.0 && i >= n - n / 25; // the last to arrive
        p.nobody = p.rare && i >= n - n / 50;
    }
    if (t.skipped_file) {
        for (std::size_t i = n * 6 / 10; i < n * 8 / 10; ++i) {
            pieces[i] = ui::MapPiece{};
            pieces[i].skipped = true;
        }
    }
    return pieces;
}

// Everything below the banner
std::string body(std::size_t torrent, double done, TerminalSize size, bool paused, bool fast) {
    const std::string L = "\033[2K", R = "\033[0m", D = "\033[2m", B = "\033[1m";
    std::string out = L + "\n";
    const int bar = ui::progressBarWidth(size.cols), filled = static_cast<int>(done * bar);
    std::string on, off;
    for (int i = 0; i < bar; ++i) (i < filled ? on : off) += (i < filled ? "━" : "─");
    const int pct = static_cast<int>(done * 1000 + 0.5);
    const std::string pad = pct < 100 ? "  " : pct < 1000 ? " " : ""; // as wide as "100.0"
    out += L + B + "\033[36m" + kTorrents[torrent].name + R + (paused ? "   \033[33m[Paused]" : "   \033[32m[Downloading]") + R + "\n" + L + "\n";
    out += L + "[\033[32m" + on + R + D + off + R + "]  " + B + pad + std::to_string(pct / 10) + "." + std::to_string(pct % 10) + "%" + R + "\n" + L + "\n";
    const int tenths = static_cast<int>(done * 2636 + 0.5);
    out += L + D + "  Downloaded : " + R + std::to_string(tenths / 10) + "." + std::to_string(tenths % 10) + " MB / 263.6 MB\n";
    out += L + D + "  Speed      : " + R + "\033[32m↓ 8.6 MB/s" + R + "    \033[33m↑ 138 kB/s" + R + "\n";
    out += L + D + "  ETA        : " + R + B + std::to_string(static_cast<int>((1.0 - done) * 30 + 0.5)) + "s" + R + D + "           Peers: " + R + "29\n";
    out += L + D + "  Updates    : " + R + B + (fast ? "20 per second (new)" : "1 per second (old)") + R + "\n";
    out += ui::renderPieceMap(simulate(kTorrents[torrent], done), size.cols, size.rows - 14, ui::detectColorMode());
    return out + L + "\n" + L + D + "[f] Fast/slow  [t] Torrent  [Space] Pause  [r] Restart  [q] Done" + R;
}

volatile std::sig_atomic_t g_stop = 0;

} // namespace

int main(int argc, char** argv) {
    std::size_t torrent = 0;
    if (argc == 4 && std::string(argv[1]) == "--still") {
        std::cout << "\033[H" << ui::bannerLine(80) << "\n"
                  << body(std::stoul(argv[2]) % kTorrentCount, std::stod(argv[3]) / 100, {}, false, true) << "\n";
        return 0;
    }
    TerminalInput term;
    if (!term.enable()) {
        std::cerr << "Run this in a terminal.\n";
        return 1;
    }
    std::signal(SIGINT, [](int) { g_stop = 1; });
    ui::enterAltScreen();
    using clock = std::chrono::steady_clock;
    double done = 0.0;  // real progress
    double shown = 0.0; // what was last drawn
    bool paused = false;
    bool fast = true;
    auto last = clock::now();
    auto last_draw = last - std::chrono::seconds(2);
    bool redraw = true;
    while (!g_stop) {
        const auto now = clock::now();
        if (!paused) done = std::min(1.0, done + std::chrono::duration<double>(now - last).count() / 30);
        last = now;
        if (redraw || now - last_draw >= std::chrono::milliseconds(fast ? 50 : 1000)) {
            if (!redraw || fast) shown = done;
            if (!redraw) last_draw = now;
            redraw = false;
            ui::beginFrame();
            std::cout << body(torrent, shown, get_terminal_size(), paused, fast);
            ui::endFrame();
        }
        const KeyEvent ev = term.poll_key(fast ? 10 : 100);
        if (ev.type == KeyType::None) continue;
        redraw = true;
        if (ev.type == KeyType::Space) paused = !paused;
        if (ev.type == KeyType::Char) {
            if (ev.ch == 'q') break;
            if (ev.ch == 'f') fast = !fast;
            if (ev.ch == 't') torrent = (torrent + 1) % kTorrentCount;
            if (ev.ch == 'r') done = shown = 0.0;
        }
    }
    ui::leaveAltScreen();
    return 0;
}
