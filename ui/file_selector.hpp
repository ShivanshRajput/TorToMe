#ifndef UI_FILE_SELECTOR_HPP
#define UI_FILE_SELECTOR_HPP

#include <functional>
#include <string>
#include <vector>

namespace ui {

struct FileEntry {
    std::string path;
    long long size_bytes = 0;
    bool selected = true;
};

// Interactive terminal checkbox UI for selecting/deselecting files in a multi-file torrent.
// Controls: Up/Down or j/k to move, Space to toggle, a = all, n = none, Enter = confirm, q/Esc = cancel.
// interrupted (optional) is checked continuously so Ctrl+C cancels too.
// Returns true if user confirmed (updating entry.selected flags), false if cancelled.
bool selectFilesInteractive(const std::string& torrent_name,
                            std::vector<FileEntry>& files,
                            long long free_space_bytes,
                            const std::function<bool()>& interrupted = {});

} // namespace ui

#endif // UI_FILE_SELECTOR_HPP
