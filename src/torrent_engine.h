#ifndef TORRENT_ENGINE_H
#define TORRENT_ENGINE_H

#include <string>
#include <atomic>
#include <memory>

// EngineOptions used by main to configure engine
struct EngineOptions {
    int ulimit_bps = 0; // bytes/sec (0 = unlimited)
    int dlimit_bps = 0; // bytes/sec (0 = unlimited)
    bool show_peers = false; // peer table instead of the piece map
    bool notify_on_finish = true;
    bool seed_after_finish = true; // keep sharing until the user stops it
    std::string save_path;
    std::string source; // magnet URI or path to .torrent file
};

class TorrentEngine {
public:
    explicit TorrentEngine(const EngineOptions& opts);
    ~TorrentEngine();

    // Add magnet and initialize; returns true on success
    bool start();

    // Block until the user quits, or until finished when not seeding.
    // Returns false if the torrent failed.
    bool loop();

    // Stop and cleanup early
    void stop();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

#endif // TORRENT_ENGINE_H
