#ifndef NOTIFY_H
#define NOTIFY_H

#include <string>

// Send a desktop notification when a download finishes (best-effort, no shell).
void notify_download_finished(const std::string& torrent_name, const std::string& save_path);

#endif // NOTIFY_H
