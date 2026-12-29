#include "peer_table.hpp"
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

int peerTerminalCols() {
#if !defined(_WIN32)
    winsize ws{};
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 20) {
        return static_cast<int>(ws.ws_col);
    }
#endif
    return 80;
}

} // namespace

void renderPeerTable(const std::vector<PeerInfo> &peers, int max_rows) {
    if (max_rows <= 0) {
        std::cout << "\033[2K\n\033[2KPeers: " << peers.size() << " (enlarge terminal to show table)\n";
        return;
    }

    int cols = peerTerminalCols();
    // Fixed columns: Port(7) + Prog(7) + Down(9) + Up(9) + Choked(7) + Int(5) = 44
    bool compact = (cols < 104);
    int ip_w = compact ? std::clamp(cols - 45, 16, 40) : 42;
    int port_w = compact ? 7 : 8;
    int prog_w = compact ? 7 : 12;
    int down_w = compact ? 9 : 12;
    int up_w   = compact ? 9 : 12;
    int chk_w  = compact ? 7 : 10;
    int int_w  = compact ? 5 : 12;
    int sep_w  = std::min(cols, ip_w + port_w + prog_w + down_w + up_w + chk_w + int_w);

    std::cout << "\033[2K\n\033[2K\033[1mActive Peers:\033[0m\n";

    std::cout << "\033[2K" << std::left
              << std::setw(ip_w)   << "IP"
              << std::setw(port_w) << "Port"
              << std::setw(prog_w) << (compact ? "Prog" : "Progress")
              << std::setw(down_w) << (compact ? "Down" : "Down(kB/s)")
              << std::setw(up_w)   << (compact ? "Up" : "Up(kB/s)")
              << std::setw(chk_w)  << (compact ? "Choke" : "Choked")
              << std::setw(int_w)  << (compact ? "Int" : "Interested")
              << "\n";

    std::cout << "\033[2K" << std::string(static_cast<std::size_t>(std::max(10, sep_w)), '-') << "\n";

    int shown = 0;
    for (const auto& p : peers) {
        if (shown >= max_rows) break;
        ++shown;

        std::string ip = p.ip;
        if (static_cast<int>(ip.size()) > ip_w - 1 && ip_w > 4) {
            ip = ip.substr(0, static_cast<std::size_t>(ip_w - 4)) + "...";
        }

        std::ostringstream prog;
        prog << std::fixed << std::setprecision(0) << p.progress << "%";

        std::cout << "\033[2K" << std::left
                  << std::setw(ip_w)   << ip
                  << std::setw(port_w) << p.port
                  << std::setw(prog_w) << prog.str()
                  << std::setw(down_w) << p.down_kBps
                  << std::setw(up_w)   << p.up_kBps
                  << std::setw(chk_w)  << (p.choked ? "Yes" : "No")
                  << std::setw(int_w)  << (p.interested ? "Yes" : "No")
                  << "\n";
    }

    int hidden = static_cast<int>(peers.size()) - shown;
    if (hidden > 0) {
        std::cout << "\033[2K\033[2m  ... and " << hidden << " more peer"
                  << (hidden == 1 ? "" : "s") << "\033[0m\n";
    }
}

} // namespace ui
