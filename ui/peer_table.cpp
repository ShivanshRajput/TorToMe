#include "peer_table.hpp"
#include "progress_bar.hpp"
#include "../src/terminal_size.h"
#include <algorithm>
#include <iomanip>
#include <iostream>
#include <sstream>

namespace ui {

void renderPeerTable(const std::vector<PeerInfo> &peers, int max_rows) {
    if (max_rows <= 0) {
        std::cout << "\033[2K\n\033[2KPeers: " << peers.size() << " (enlarge terminal to show table)\n";
        return;
    }

    // As wide as the header, progress bar and piece map. The address takes whatever
    // the other columns leave; narrow windows drop columns from the right.
    struct Column { const char* title; int width; };
    std::vector<Column> columns = {{"Port", 7}, {"Prog", 7}, {"Down kB/s", 11}, {"Up kB/s", 9}, {"Choke", 7}, {"Int", 3}};
    const int cols = get_terminal_size().cols;
    const int width = std::min(cols, progressLineWidth(cols));
    int ip_w = width;
    for (const Column& c : columns) ip_w -= c.width;
    while (ip_w < 17 && !columns.empty()) {
        ip_w += columns.back().width;
        columns.pop_back();
    }

    std::cout << "\033[2K\n\033[2K\033[1mActive Peers:\033[0m\n";
    std::cout << "\033[2K" << std::left << std::setw(ip_w) << "IP";
    for (const Column& c : columns) std::cout << std::setw(c.width) << c.title;
    std::cout << "\n\033[2K" << std::string(static_cast<std::size_t>(width), '-') << "\n";

    int shown = 0;
    for (const auto& p : peers) {
        if (shown >= max_rows) break;
        ++shown;

        std::string ip = p.ip;
        if (static_cast<int>(ip.size()) > ip_w - 1) {
            ip = ip.substr(0, static_cast<std::size_t>(ip_w - 4)) + "...";
        }
        std::ostringstream prog;
        prog << std::fixed << std::setprecision(0) << p.progress << "%";

        const std::string values[] = {std::to_string(p.port), prog.str(), std::to_string(p.down_kBps),
                                      std::to_string(p.up_kBps), p.choked ? "Yes" : "No", p.interested ? "Yes" : "No"};
        std::cout << "\033[2K" << std::left << std::setw(ip_w) << ip;
        for (std::size_t i = 0; i < columns.size(); ++i) std::cout << std::setw(columns[i].width) << values[i];
        std::cout << "\n";
    }

    int hidden = static_cast<int>(peers.size()) - shown;
    if (hidden > 0) {
        std::cout << "\033[2K\033[2m  ... and " << hidden << " more peer"
                  << (hidden == 1 ? "" : "s") << "\033[0m\n";
    }
}

} // namespace ui
