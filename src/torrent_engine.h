#ifndef TORRENT_ENGINE_H
#define TORRENT_ENGINE_H

#include <string>
#include <atomic>
#include <memory>

// EngineOptions used by main to configure engine
struct EngineOptions {
    int ulimit_bps = 0; // bytes/sec (0 = unlimited)
    int dlimit_bps = 0; // bytes/sec (0 = unlimited)
    bool verbose = true;
    bool notify_on_finish = true;
    std::string save_path;
    std::string source; // magnet URI or path to .torrent file
};

class TorrentEngine {
public:
    explicit TorrentEngine(const EngineOptions& opts);
    ~TorrentEngine();

    // Add magnet and initialize; returns true on success
    bool start();

    // Block until finished (handles display updates itself)
    void loop();

    // Stop and cleanup early
    void stop();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

#endif // TORRENT_ENGINE_H
