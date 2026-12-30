#ifndef NOTIFY_H
#define NOTIFY_H

#include <string>

// Send a desktop notification when a download finishes (best-effort, no shell).
// Deliberately leaves out the torrent name: desktops may keep a notification history
void notify_download_finished();

#endif // NOTIFY_H
