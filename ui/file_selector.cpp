#include "file_selector.hpp"
#include "../src/terminal_input.h"

#include <algorithm>
#include <cctype>
#include <iomanip>
#include <iostream>
#include <sstream>

namespace ui {

namespace {

const char* RESET  = "\033[0m";
const char* BOLD   = "\033[1m";
const char* DIM    = "\033[2m";
const char* RED    = "\033[31m";
const char* GREEN  = "\033[32m";
const char* CYAN   = "\033[36m";

std::string formatBytesShort(long long bytes) {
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

std::string truncatePath(const std::string& s, std::size_t max_len) {
    if (s.size() <= max_len) return s;
    if (max_len <= 3) return s.substr(0, max_len);
    return "..." + s.substr(s.size() - (max_len - 3));
}

} // namespace

bool selectFilesInteractive(const std::string& torrent_name,
                            std::vector<FileEntry>& files,
                            long long free_space_bytes,
                            const std::function<bool()>& interrupted) {
    if (files.empty()) return true;

    TerminalInput term;
    if (!term.enable()) {
        // Non-TTY stdin: keep all files selected without blocking
        return true;
    }

    const std::size_t window_size = 14;
    std::size_t cursor = 0;
    std::size_t scroll = 0;
    std::string status_msg;

    while (true) {
        if (cursor < scroll) {
            scroll = cursor;
        } else if (cursor >= scroll + window_size) {
            scroll = cursor - window_size + 1;
        }

        std::size_t selected_count = 0;
        long long selected_bytes = 0;
        for (const auto& f : files) {
            if (f.selected) {
                ++selected_count;
                selected_bytes += f.size_bytes;
            }
        }

        std::ostringstream frame;
        frame << "\033[H\033[2K" << CYAN
              << "==================== tor_to_me Torrent Client ===================="
              << RESET << "\n\033[2K\n";
        frame << "\033[2K" << BOLD << CYAN << "Select Files to Download · " << RESET << BOLD << torrent_name << RESET << "\n";
        frame << "\033[2K" << DIM << "Showing " << (scroll + 1) << "-"
              << std::min(scroll + window_size, files.size())
              << " of " << files.size() << " files" << RESET << "\n\033[2K\n";

        std::size_t end = std::min(scroll + window_size, files.size());
        for (std::size_t i = scroll; i < end; ++i) {
            bool is_cur = (i == cursor);
            frame << "\033[2K" << (is_cur ? (std::string(BOLD) + CYAN + "› " + RESET) : "  ");
            frame << (files[i].selected
                          ? (std::string(GREEN) + "[x]" + RESET)
                          : (std::string(DIM) + "[ ]" + RESET))
                  << " ";

            std::string label = truncatePath(files[i].path, 52);
            if (is_cur) {
                frame << BOLD << std::left << std::setw(52) << label << RESET;
            } else if (!files[i].selected) {
                frame << DIM << std::left << std::setw(52) << label << RESET;
            } else {
                frame << std::left << std::setw(52) << label;
            }
            frame << "  " << std::right << std::setw(9) << formatBytesShort(files[i].size_bytes) << "\n";
        }

        frame << "\033[2K\n";
        bool low_space = (free_space_bytes >= 0 && selected_bytes > free_space_bytes);
        frame << "\033[2KSelected: " << BOLD << selected_count << " / " << files.size() << " files" << RESET
              << "  (" << (low_space ? RED : GREEN) << formatBytesShort(selected_bytes) << RESET;
        if (free_space_bytes >= 0) {
            frame << " / " << formatBytesShort(free_space_bytes) << " free";
        }
        frame << ")\n";

        if (!status_msg.empty()) {
            frame << "\033[2K" << RED << status_msg << RESET << "\n";
        }
        frame << "\033[2K\n\033[2K" << DIM
              << "[↑/↓ or j/k] Move   [Space] Toggle   [a] All   [n] None   [Enter] Confirm   [q]/Ctrl+C Cancel"
              << RESET << "\n\033[J";

        std::cout << frame.str() << std::flush;

        KeyEvent ev = term.poll_key(200);
        if (interrupted && interrupted()) {
            term.restore();
            return false;
        }
        if (ev.type == KeyType::None) continue;
        status_msg.clear();

        if (ev.type == KeyType::Up || (ev.type == KeyType::Char && (ev.ch == 'k' || ev.ch == 'K'))) {
            cursor = (cursor == 0) ? (files.size() - 1) : (cursor - 1);
        } else if (ev.type == KeyType::Down || (ev.type == KeyType::Char && (ev.ch == 'j' || ev.ch == 'J'))) {
            cursor = (cursor + 1) % files.size();
        } else if (ev.type == KeyType::Space) {
            files[cursor].selected = !files[cursor].selected;
        } else if (ev.type == KeyType::Char && (ev.ch == 'a' || ev.ch == 'A')) {
            for (auto& f : files) f.selected = true;
        } else if (ev.type == KeyType::Char && (ev.ch == 'n' || ev.ch == 'N')) {
            for (auto& f : files) f.selected = false;
        } else if (ev.type == KeyType::Enter) {
            if (selected_count == 0) {
                status_msg = "Select at least one file to download, or press 'q' to cancel.";
                continue;
            }
            term.restore();
            return true;
        } else if (ev.type == KeyType::Escape ||
                   (ev.type == KeyType::Char && (ev.ch == 'q' || ev.ch == 'Q'))) {
            term.restore();
            return false;
        }
    }
}

} // namespace ui
