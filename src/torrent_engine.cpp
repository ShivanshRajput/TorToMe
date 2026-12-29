#include "torrent_engine.h"
#include "config.h"
#include "notify.h"
#include "ui.h"

#include <libtorrent/alert_types.hpp>
#include <libtorrent/magnet_uri.hpp>
#include <libtorrent/peer_info.hpp>
#include <libtorrent/session.hpp>
#include <libtorrent/settings_pack.hpp>
#include <libtorrent/torrent_info.hpp>
#include <libtorrent/torrent_status.hpp>

#include <algorithm>
#include <chrono>
#include <csignal>
#include <deque>
#include <iostream>
#include <thread>
#include <type_traits>
#include <vector>

namespace lt = libtorrent;

static volatile std::sig_atomic_t g_sigint = 0;
static void sigint_handler(int) { g_sigint = 1; }

namespace {

std::string state_to_label(const lt::torrent_status& s, bool user_paused) {
    if (user_paused) {
        return "Paused";
    }
    if (s.is_finished) {
        return s.is_seeding ? "Seeding" : "Finished";
    }
    switch (s.state) {
        case lt::torrent_status::checking_files:
        case lt::torrent_status::checking_resume_data:
            return "Checking files";
        case lt::torrent_status::downloading_metadata:
            return "Fetching metadata";
        case lt::torrent_status::downloading:
            return "Downloading";
        case lt::torrent_status::finished:
            return "Finished";
        case lt::torrent_status::seeding:
            return "Seeding";
        default:
            return "Active";
    }
}

} // namespace

struct TorrentEngine::Impl {
    EngineOptions opts;
    std::unique_ptr<lt::session> ses;
    lt::torrent_handle th;
    std::atomic<bool> running{true};
    bool metadata_checked = false;
    bool finish_notified = false;
    bool download_timer_started = false;
    bool user_paused = false;
    std::chrono::steady_clock::time_point download_start_time{};
    double smoothed_down_bps = 0.0;
    std::deque<std::string> event_log;

    Impl(const EngineOptions& o) : opts(o) {
        lt::settings_pack sp;
        sp.set_int(lt::settings_pack::alert_mask,
                   lt::alert::status_notification |
                   lt::alert::error_notification |
                   lt::alert::storage_notification |
                   lt::alert::tracker_notification);

        // Speed tuning: keep rarest-first, enable discovery protocols, scale disk I/O threads
        sp.set_bool(lt::settings_pack::enable_dht, true);
        sp.set_bool(lt::settings_pack::enable_lsd, true);
        sp.set_bool(lt::settings_pack::enable_upnp, true);
        sp.set_bool(lt::settings_pack::enable_natpmp, true);

        unsigned hw = std::thread::hardware_concurrency();
        int aio = static_cast<int>(std::clamp(hw > 0 ? hw : 4u, 4u, 16u));
        sp.set_int(lt::settings_pack::aio_threads, aio);
        sp.set_int(lt::settings_pack::connections_limit, 400);
        sp.set_int(lt::settings_pack::max_out_request_queue, 1500);
        sp.set_int(lt::settings_pack::max_allowed_in_request_queue, 2000);

        sp.set_int(lt::settings_pack::download_rate_limit, opts.dlimit_bps > 0 ? opts.dlimit_bps : 0);
        sp.set_int(lt::settings_pack::upload_rate_limit, opts.ulimit_bps > 0 ? opts.ulimit_bps : 0);

        ses = std::make_unique<lt::session>(sp);
    }

    ~Impl() {
        if (ses) ses.reset();
    }

    void log_event(const std::string& msg) {
        if (msg.empty()) return;
        event_log.push_back(msg);
        while (event_log.size() > 4) {
            event_log.pop_front();
        }
    }

    void pause_torrent() {
        if (!th.is_valid()) return;
        user_paused = true;
        th.unset_flags(lt::torrent_flags::auto_managed);
        th.pause();
    }

    void resume_torrent() {
        if (!th.is_valid()) return;
        user_paused = false;
        th.set_flags(lt::torrent_flags::auto_managed);
        th.resume();
    }

    bool verify_disk_space_once() {
        if (metadata_checked || !th.is_valid()) return true;
        auto ti = th.torrent_file();
        if (!ti) return true;

        metadata_checked = true;
        if (!download_timer_started) {
            download_start_time = std::chrono::steady_clock::now();
            download_timer_started = true;
        }

        lt::torrent_status s = th.status();
        long long required = s.total_wanted > 0 ? static_cast<long long>(s.total_wanted)
                                                : static_cast<long long>(ti->total_size());
        long long free_bytes = get_free_space_bytes(opts.save_path);
        if (free_bytes >= 0 && required > 0 && free_bytes < required) {
            pause_torrent();
            log_event("Low disk space! Download paused pending confirmation.");
            bool proceed = ui::confirmInsufficientSpace(ti->name(), required, free_bytes, opts.save_path);
            if (!proceed) {
                log_event("Cancelled due to insufficient disk space.");
                running = false;
                return false;
            }
            resume_torrent();
            log_event("Continuing despite low disk space warning.");
        }
        return true;
    }

    bool add_source() {
        lt::error_code ec;
        lt::add_torrent_params params;

        if (opts.source.rfind("magnet:?", 0) == 0) {
            params = lt::parse_magnet_uri(opts.source, ec);
            if (ec) {
                std::cerr << "Failed to parse magnet: " << ec.message() << '\n';
                return false;
            }
        } else {
            auto ti = std::make_shared<lt::torrent_info>(opts.source, ec);
            if (ec) {
                std::cerr << "Failed to load .torrent file '" << opts.source << "': " << ec.message() << '\n';
                return false;
            }
            params.ti = ti;
        }

        params.save_path = opts.save_path;
        th = ses->add_torrent(params, ec);
        if (ec) {
            std::cerr << "add_torrent error: " << ec.message() << '\n';
            return false;
        }
        return true;
    }

    void handle_alerts(std::vector<lt::alert*>& alerts) {
        for (lt::alert* a : alerts) {
            if (auto* at = lt::alert_cast<lt::add_torrent_alert>(a)) {
                auto name = at->handle.is_valid() && at->handle.torrent_file()
                                ? at->handle.torrent_file()->name()
                                : std::string("(fetching metadata)");
                log_event("Added: " + name);
            } else if (auto* mr = lt::alert_cast<lt::metadata_received_alert>(a)) {
                auto ti = mr->handle.torrent_file();
                log_event("Metadata received: " + (ti ? ti->name() : std::string("(unknown)")));
                verify_disk_space_once();
            } else if (auto* tr = lt::alert_cast<lt::tracker_error_alert>(a)) {
                log_event("Tracker warning: " + tr->error.message());
            } else if (auto* fin = lt::alert_cast<lt::torrent_finished_alert>(a)) {
                log_event("Finished: " + fin->handle.status().name);
                running = false;
            } else if (auto* err = lt::alert_cast<lt::torrent_error_alert>(a)) {
                log_event("Error: " + err->error.message());
                running = false;
            }
        }
    }
};

TorrentEngine::TorrentEngine(const EngineOptions& opts) : impl_(std::make_unique<Impl>(opts)) {
    std::signal(SIGINT, sigint_handler);
    std::signal(SIGTERM, sigint_handler);
}

TorrentEngine::~TorrentEngine() {
    stop();
}

bool TorrentEngine::start() {
    if (!impl_) return false;
    if (!impl_->add_source()) return false;
    if (impl_->th.torrent_file() && !impl_->verify_disk_space_once()) {
        return false;
    }
    return true;
}

void TorrentEngine::loop() {
    using namespace std::chrono_literals;
    auto fallback_start_time = std::chrono::steady_clock::now();

    ui::init();

    while (impl_->running && !g_sigint) {
        std::vector<lt::alert*> alerts;
        impl_->ses->pop_alerts(&alerts);
        if (!alerts.empty()) impl_->handle_alerts(alerts);
        if (!impl_->running || g_sigint) break;

        // Also catch metadata availability even if alert arrived early
        if (impl_->th.is_valid() && impl_->th.torrent_file() && !impl_->metadata_checked) {
            if (!impl_->verify_disk_space_once()) break;
        }

        ui::clear();

        if (impl_->th.is_valid()) {
            lt::torrent_status s = impl_->th.status();

            // Smooth download speed for a steady ETA (EMA)
            double cur_bps = static_cast<double>(s.download_rate);
            if (cur_bps > 0.0) {
                impl_->smoothed_down_bps = (impl_->smoothed_down_bps <= 0.0)
                                               ? cur_bps
                                               : (0.7 * impl_->smoothed_down_bps + 0.3 * cur_bps);
            } else {
                impl_->smoothed_down_bps *= 0.5;
            }

            long long remaining_bytes = static_cast<long long>(s.total_wanted) -
                                        static_cast<long long>(s.total_wanted_done);
            int eta_seconds = -1;
            if (!s.is_finished && remaining_bytes > 0 && impl_->smoothed_down_bps > 100.0) {
                eta_seconds = static_cast<int>(static_cast<double>(remaining_bytes) / impl_->smoothed_down_bps);
            }

            std::string name = s.name;
            if (name.empty() && impl_->th.torrent_file()) name = impl_->th.torrent_file()->name();
            if (name.empty()) name = "(fetching metadata)";

            ui::DownloadStats stats;
            stats.name = name;
            stats.state = state_to_label(s, impl_->user_paused);
            stats.progress_percent = (s.total_wanted > 0)
                                         ? (100.0 * static_cast<double>(s.total_wanted_done) /
                                            static_cast<double>(s.total_wanted))
                                         : 0.0;
            stats.done_bytes = static_cast<long long>(s.total_wanted_done);
            stats.total_bytes = static_cast<long long>(s.total_wanted);
            stats.down_kBps = static_cast<double>(s.download_rate) / 1024.0;
            stats.up_kBps = static_cast<double>(s.upload_rate) / 1024.0;
            stats.eta_seconds = eta_seconds;
            stats.seeders = s.num_seeds;
            stats.peers = s.num_peers;
            stats.dlimit_bps = impl_->opts.dlimit_bps;
            stats.ulimit_bps = impl_->opts.ulimit_bps;

            ui::showDownloadStatus(stats);

            ui::SpeedSample smp;
            smp.down_kBps = static_cast<int>(s.download_rate / 1024);
            smp.up_kBps = static_cast<int>(s.upload_rate / 1024);
            smp.done_bytes = static_cast<long long>(s.total_wanted_done);
            smp.total_bytes = static_cast<long long>(s.total_wanted);
            smp.peers = s.num_peers;

            if (impl_->opts.verbose) {
                std::vector<lt::peer_info> peers;
                impl_->th.get_peer_info(peers);
                std::vector<ui::PeerInfo> out;
                out.reserve(peers.size());
                for (auto const& p : peers) {
                    ui::PeerInfo pi;
                    pi.ip = p.ip.address().to_string();
                    pi.port = p.ip.port();

                    #if defined(PS_PROGRESS_PPM)
                    pi.progress = p.progress_ppm / 10000.0f;
                    #else
                    if constexpr (std::is_member_object_pointer<decltype(&lt::peer_info::progress)>::value) {
                        pi.progress = static_cast<float>(p.progress * 100.0f);
                    } else {
                        pi.progress = p.progress_ppm / 10000.0f;
                    }
                    #endif

                    pi.down_kBps = static_cast<int>(p.down_speed / 1024);
                    pi.up_kBps = static_cast<int>(p.up_speed / 1024);
                    pi.choked = (p.flags & lt::peer_info::choked) != 0;
                    pi.interested = (p.flags & lt::peer_info::interesting) != 0;
                    out.push_back(pi);
                }
                ui::showPeers(out, s.num_peers, true);
            } else {
                std::vector<ui::PeerInfo> empty;
                ui::showPeers(empty, s.num_peers, false);
            }

            ui::showEventLog(impl_->event_log);

            if (s.is_finished) {
                auto start_ref = impl_->download_timer_started ? impl_->download_start_time : fallback_start_time;
                std::cout << "\nAll files completed.\n";
                ui::printSummary(name, smp, start_ref);
                if (impl_->opts.notify_on_finish && !impl_->finish_notified) {
                    impl_->finish_notified = true;
                    notify_download_finished(name, impl_->opts.save_path);
                }
                impl_->running = false;
            } else {
                std::cout << "\n\033[2mPress Ctrl+C to stop and exit safely.\033[0m\n";
            }
        } else {
            ui::DownloadStats stats;
            stats.name = "(waiting for metadata)";
            stats.state = "Fetching metadata";
            stats.dlimit_bps = impl_->opts.dlimit_bps;
            stats.ulimit_bps = impl_->opts.ulimit_bps;
            ui::showDownloadStatus(stats);
            std::vector<ui::PeerInfo> empty;
            ui::showPeers(empty, 0, impl_->opts.verbose);
            ui::showEventLog(impl_->event_log);
            std::cout << "\n\033[2mPress Ctrl+C to stop and exit safely.\033[0m\n";
        }

        std::this_thread::sleep_for(1s);
    }

    // Handle completion when torrent_finished_alert ended the loop before the render tick
    if (!g_sigint && impl_->th.is_valid()) {
        lt::torrent_status s = impl_->th.status();
        if (s.is_finished && !impl_->finish_notified) {
            std::string name = s.name.empty() && impl_->th.torrent_file()
                                   ? impl_->th.torrent_file()->name()
                                   : s.name;
            ui::SpeedSample smp;
            smp.done_bytes = static_cast<long long>(s.total_wanted_done);
            smp.total_bytes = static_cast<long long>(s.total_wanted);
            smp.peers = s.num_peers;
            auto start_ref = impl_->download_timer_started ? impl_->download_start_time : fallback_start_time;
            std::cout << "\nAll files completed.\n";
            ui::printSummary(name.empty() ? "(unknown)" : name, smp, start_ref);
            if (impl_->opts.notify_on_finish) {
                impl_->finish_notified = true;
                notify_download_finished(name.empty() ? "Download" : name, impl_->opts.save_path);
            }
        }
    }

    ui::shutdown();
    if (g_sigint) {
        std::cout << "\nStopped safely. Partial files are saved in: " << impl_->opts.save_path << "\n";
    } else {
        std::cout << "\nExiting...\n";
    }
}

void TorrentEngine::stop() {
    if (!impl_) return;
    impl_->running = false;
    if (impl_->ses) impl_->ses.reset();
}
