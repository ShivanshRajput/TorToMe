#include "torrent_engine.h"
#include "config.h"
#include "notify.h"
#include "terminal_input.h"
#include "terminal_size.h"
#include "ui.h"
#include "../ui/file_selector.hpp"
#include "../ui/piece_map.hpp"

#include <libtorrent/alert_types.hpp>
#include <libtorrent/download_priority.hpp>
#include <libtorrent/magnet_uri.hpp>
#include <libtorrent/version.hpp>
#if LIBTORRENT_VERSION_NUM >= 20100
#include <libtorrent/load_torrent.hpp>
#endif
#include <libtorrent/peer_info.hpp>
#include <libtorrent/read_resume_data.hpp>
#include <libtorrent/session.hpp>
#include <libtorrent/settings_pack.hpp>
#include <libtorrent/torrent_info.hpp>
#include <libtorrent/torrent_status.hpp>
#include <libtorrent/write_resume_data.hpp>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <csignal>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <thread>
#include <type_traits>
#include <vector>

namespace lt = libtorrent;
namespace fs = std::filesystem;

static volatile std::sig_atomic_t g_sigint = 0;
static void sigint_handler(int) { g_sigint = 1; }

namespace {

constexpr int kFrameMs = 50; // 20 frames per second while downloading

// libtorrent 2.1 renamed these; support both 2.0 and 2.1
const lt::file_storage& file_layout(const lt::torrent_info& ti) {
#if LIBTORRENT_VERSION_NUM >= 20100
    return ti.layout();
#else
    return ti.files();
#endif
}

lt::tcp::endpoint peer_endpoint(const lt::peer_info& p) {
#if LIBTORRENT_VERSION_NUM >= 20100
    return p.remote_endpoint();
#else
    return p.ip;
#endif
}

void install_signal_handlers() {
#if defined(_WIN32)
    std::signal(SIGINT, sigint_handler);
    std::signal(SIGTERM, sigint_handler);
#else
    // No SA_RESTART: Ctrl+C must also interrupt prompts that wait for a typed line
    struct sigaction sa {};
    sa.sa_handler = sigint_handler;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGINT, &sa, nullptr);
    sigaction(SIGTERM, &sa, nullptr);
    sigaction(SIGHUP, &sa, nullptr); // terminal window closed
#endif
}

std::string info_hash_to_hex(const lt::info_hash_t& ih) {
    lt::sha1_hash h = ih.get_best();
    std::ostringstream oss;
    oss << std::hex << std::setfill('0');
    for (unsigned char byte : h) {
        oss << std::setw(2) << static_cast<unsigned>(byte);
    }
    return oss.str();
}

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

bool read_file_bytes(const fs::path& p, std::vector<char>& out) {
    std::ifstream in(p, std::ios::binary | std::ios::ate);
    if (!in) return false;
    auto size = in.tellg();
    if (size <= 0) return false;
    out.resize(static_cast<std::size_t>(size));
    in.seekg(0, std::ios::beg);
    return static_cast<bool>(in.read(out.data(), size));
}

bool write_file_atomic(const fs::path& p, const std::vector<char>& data) {
    std::error_code ec;
    fs::create_directories(p.parent_path(), ec);
    if (ec) return false;
    // Resume files name the torrent, so keep other users of this computer out
    fs::permissions(p.parent_path(), fs::perms::owner_all, ec);

    fs::path tmp = p;
    tmp += ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out) return false;
        out.write(data.data(), static_cast<std::streamsize>(data.size()));
        if (!out.good()) return false;
    }
    fs::rename(tmp, p, ec);
    if (ec) {
        fs::remove(tmp, ec);
        return false;
    }
    return true;
}

} // namespace

struct TorrentEngine::Impl {
    EngineOptions opts;
    std::unique_ptr<lt::session> ses;
    lt::torrent_handle th;
    std::atomic<bool> running{true};
    bool metadata_checked = false;
    bool finish_notified = false;
    bool completed = false;
    bool download_timer_started = false;
    bool user_paused = false;
    bool quit_requested = false;
    bool resumed_from_state = false;
    bool resume_saved_ack = false;
    int peer_sort_mode = 0; // 0 = Down speed, 1 = Progress, 2 = Up speed
    TerminalInput* active_term = nullptr;
    std::string torrent_hash_hex;
    fs::path resume_file_path;
    std::chrono::steady_clock::time_point download_start_time{};
    std::chrono::steady_clock::time_point last_resume_save{};
    double smoothed_down_bps = 0.0;
    bool seeding = false; // finished, and still sharing until the user stops
    std::chrono::steady_clock::time_point finished_time{};
    std::string error_message;
    // These change slowly or are costly to ask for, so they are refreshed once a second
    std::vector<lt::download_priority_t> piece_priorities;
    std::vector<int> piece_availability;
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
        last_resume_save = std::chrono::steady_clock::now();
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

    // The limit keys control downloading, or uploading once we are seeding
    int active_limit_bps() const { return seeding ? opts.ulimit_bps : opts.dlimit_bps; }
    std::string limit_name() const { return seeding ? "Upload limit" : "Download limit"; }

    void set_active_limit_bps(int bps) {
        bps = bps > 0 ? bps : 0;
        (seeding ? opts.ulimit_bps : opts.dlimit_bps) = bps;
        if (!ses) return;
        lt::settings_pack sp;
        sp.set_int(seeding ? lt::settings_pack::upload_rate_limit : lt::settings_pack::download_rate_limit, bps);
        ses->apply_settings(sp);
    }

    const char* peer_sort_label() const {
        switch (peer_sort_mode) {
            case 1:  return "Progress%";
            case 2:  return "Up↑";
            default: return "Down↓";
        }
    }

    void print_live_controls() const {
        // Fits on one 80-col line with no trailing newline so row 1 never scrolls off
        std::cout << "\033[2K\n\033[2K\033[2m"
                  << (seeding ? "[q] Stop seeding  " : "")
                  << "[p] " << (user_paused ? "Resume" : "Pause")
                  << (opts.show_peers ? std::string("  [v] Map  [s] Sort:") + peer_sort_label() : "  [v] Peers")
                  << "  [+/-] Lim  [0] Max" << (seeding ? "" : "  [q]/Ctrl+C Quit")
                  << "\033[0m";
    }

    // Current state of every piece, for the piece map
    std::vector<ui::MapPiece> collect_pieces(const lt::torrent_status& s, bool refresh_slow_data) {
        auto ti = th.torrent_file();
        const std::size_t count = ti ? static_cast<std::size_t>(ti->num_pieces()) : 0;
        std::vector<ui::MapPiece> map(count);
        auto have = [&s](std::size_t i) {
            return s.is_seeding || (i < static_cast<std::size_t>(s.pieces.size()) &&
                                    s.pieces[lt::piece_index_t{static_cast<int>(i)}]);
        };
        if (count > 0 && !s.is_seeding) {
            if (refresh_slow_data || piece_priorities.size() != count) {
                piece_priorities = th.get_piece_priorities();
                piece_availability.clear();
                // With only a few peers almost everything would count as rare
                if (s.num_peers >= 3 && !s.is_finished) th.piece_availability(piece_availability);
            }
            for (std::size_t i = 0; i < count && i < piece_priorities.size(); ++i) {
                map[i].skipped = (piece_priorities[i] == lt::dont_download);
            }
            for (const lt::partial_piece_info& p : th.get_download_queue()) {
                const auto i = static_cast<std::size_t>(static_cast<int>(p.piece_index));
                if (i >= count || p.blocks_in_piece <= 0) continue;
                // Not complete until its hash is checked, so stay below 1
                map[i].filled = std::min(0.99, static_cast<double>(p.finished + p.writing) / p.blocks_in_piece);
                map[i].arriving = !user_paused && (p.requested > 0 || p.writing > 0);
            }
            for (std::size_t i = 0; i < count && i < piece_availability.size(); ++i) {
                map[i].rare = piece_availability[i] <= 1;
                map[i].nobody = piece_availability[i] <= 0;
            }
        }
        for (std::size_t i = 0; i < count; ++i) {
            if (!have(i)) continue;
            map[i] = ui::MapPiece{};
            map[i].filled = 1.0;
        }
        return map;
    }

    void set_resume_identity(const lt::info_hash_t& ih) {
        torrent_hash_hex = info_hash_to_hex(ih);
        resume_file_path = fs::path(get_resume_dir()) / (torrent_hash_hex + ".fastresume");
    }

    void request_resume_save() {
        if (!th.is_valid() || completed || resume_file_path.empty()) return;
        if (!th.torrent_file()) return; // nothing useful to resume before metadata arrives
        th.save_resume_data(lt::torrent_handle::save_info_dict);
    }

    void flush_resume_on_exit() {
        if (!ses || !th.is_valid() || completed || resume_file_path.empty() || !th.torrent_file()) {
            return;
        }
        resume_saved_ack = false;
        th.save_resume_data(lt::torrent_handle::save_info_dict);

        auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
        while (!resume_saved_ack && std::chrono::steady_clock::now() < deadline) {
            std::vector<lt::alert*> alerts;
            ses->pop_alerts(&alerts);
            if (!alerts.empty()) {
                handle_alerts(alerts);
            }
            if (!resume_saved_ack) {
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
            }
        }
    }

    // Forget the torrent on disk. Called as soon as a download finishes, so that no
    // record of completed torrents remains, even if the app is killed while seeding.
    void remove_resume_file() {
        if (resume_file_path.empty()) return;
        std::error_code ec;
        fs::remove(resume_file_path, ec);
        fs::path tmp = resume_file_path;
        tmp += ".tmp";
        fs::remove(tmp, ec);
    }

    void on_download_finished() {
        if (completed) return;
        completed = true; // from here on, no resume data is written
        finished_time = std::chrono::steady_clock::now();
        remove_resume_file();
        if (opts.notify_on_finish && !finish_notified) {
            finish_notified = true;
            notify_download_finished();
        }
        if (opts.seed_after_finish) {
            seeding = true;
            peer_sort_mode = 2; // uploads are what matters now
            log_event("Saved to: " + opts.save_path);
        } else {
            running = false;
        }
    }

    void print_final_summary(std::chrono::steady_clock::time_point fallback_start) const {
        if (!th.is_valid()) return;
        lt::torrent_status s = th.status();
        ui::TransferSummary sum;
        sum.name = s.name.empty() ? "(unknown)" : s.name;
        sum.done_bytes = static_cast<long long>(s.total_wanted_done);
        sum.total_bytes = static_cast<long long>(s.total_wanted);
        sum.uploaded_bytes = static_cast<long long>(s.all_time_upload);
        auto start = download_timer_started ? download_start_time : fallback_start;
        sum.download_seconds = std::chrono::duration_cast<std::chrono::seconds>(finished_time - start).count();
        ui::printSummary(sum);
    }

    void cleanup_temp_files() {
        // Release handle first so libtorrent closes any .parts file cleanly
        if (ses && th.is_valid()) {
            ses->remove_torrent(th);
            th = lt::torrent_handle{};
        }

        remove_resume_file();

        std::error_code ec;
        // Clean up any leftover libtorrent .parts file for selective multi-file downloads
        if (!torrent_hash_hex.empty()) {
            fs::path parts = fs::path(opts.save_path) / ("." + torrent_hash_hex + ".parts");
            fs::remove(parts, ec);
        }
    }

    bool verify_metadata_and_select_files() {
        if (metadata_checked || !th.is_valid()) return true;
        auto ti = th.torrent_file();
        if (!ti) return true;

        metadata_checked = true;

        // If this is a fresh multi-file torrent on an interactive terminal, let user pick files
        long long selected_bytes = static_cast<long long>(ti->total_size());
        if (!resumed_from_state && ti->num_files() > 1 && TerminalInput::is_tty()) {
            pause_torrent();
            ui::invalidateFrame(); // the picker draws over the screen
            bool was_active = (active_term && active_term->is_active());
            if (was_active) active_term->restore();

            const lt::file_storage& fs_info = file_layout(*ti);
            std::vector<ui::FileEntry> entries;
            entries.reserve(static_cast<std::size_t>(ti->num_files()));
            for (int i = 0; i < ti->num_files(); ++i) {
                lt::file_index_t idx{i};
                ui::FileEntry fe;
                fe.path = fs_info.file_path(idx);
                fe.size_bytes = fs_info.file_size(idx);
                fe.selected = true;
                entries.push_back(std::move(fe));
            }

            long long free_bytes = get_free_space_bytes(opts.save_path);
            bool confirmed = ui::selectFilesInteractive(
                ti->name(), entries, free_bytes, [] { return g_sigint != 0; });
            if (!confirmed) {
                // Never started, so leave no record of it
                remove_resume_file();
                resume_file_path.clear();
                quit_requested = true;
                running = false;
                return false;
            }

            std::vector<lt::download_priority_t> priorities;
            priorities.reserve(entries.size());
            selected_bytes = 0;
            int kept = 0;
            for (const auto& fe : entries) {
                if (fe.selected) {
                    priorities.push_back(lt::default_priority);
                    selected_bytes += fe.size_bytes;
                    ++kept;
                } else {
                    priorities.push_back(lt::dont_download);
                }
            }
            th.prioritize_files(priorities);
            resume_torrent();
            log_event("Selected " + std::to_string(kept) + " / " + std::to_string(entries.size()) + " files.");

            if (was_active) active_term->enable();
        }

        if (!download_timer_started) {
            download_start_time = std::chrono::steady_clock::now();
            download_timer_started = true;
        }

        lt::torrent_status s = th.status();
        long long remaining = std::max(0LL, selected_bytes - static_cast<long long>(s.total_wanted_done));
        long long free_bytes = get_free_space_bytes(opts.save_path);
        if (free_bytes >= 0 && remaining > 0 && free_bytes < remaining) {
            pause_torrent();
            ui::invalidateFrame(); // the question draws over the screen
            bool was_active = (active_term && active_term->is_active());
            if (was_active) active_term->restore();
            log_event("Low disk space! Download paused pending confirmation.");
            bool proceed = ui::confirmInsufficientSpace(ti->name(), remaining, free_bytes, opts.save_path);
            if (!proceed) {
                log_event("Cancelled due to insufficient disk space.");
                quit_requested = true;
                running = false;
                return false;
            }
            resume_torrent();
            log_event("Continuing despite low disk space warning.");
            if (was_active) active_term->enable();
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
            set_resume_identity(params.info_hashes);
        } else {
#if LIBTORRENT_VERSION_NUM >= 20100
            params = lt::load_torrent_file(opts.source, ec, lt::load_torrent_limits{});
#else
            params.ti = std::make_shared<lt::torrent_info>(opts.source, ec);
#endif
            if (ec) {
                std::cerr << "Failed to load .torrent file '" << opts.source << "': " << ec.message() << '\n';
                return false;
            }
            set_resume_identity(params.ti->info_hashes());
        }

        // Load saved fast-resume state only if downloaded data still exists in the target folder
        if (!resume_file_path.empty()) {
            std::vector<char> resume_buf;
            if (read_file_bytes(resume_file_path, resume_buf)) {
                lt::error_code rec;
                lt::add_torrent_params resumed = lt::read_resume_data(resume_buf, rec);
                if (!rec) {
                    bool data_present = false;
                    std::error_code fec;
                    auto check_ti = resumed.ti ? resumed.ti : params.ti;

                    // Require same save folder and at least one existing file on disk
                    bool same_folder = resumed.save_path.empty() ||
                                       (fs::weakly_canonical(resumed.save_path, fec) ==
                                        fs::weakly_canonical(opts.save_path, fec));
                    if (same_folder && check_ti) {
                        const lt::file_storage& files = file_layout(*check_ti);
                        for (int i = 0; i < check_ti->num_files(); ++i) {
                            fs::path fp = fs::path(opts.save_path) / files.file_path(lt::file_index_t{i});
                            if (fs::exists(fp, fec)) {
                                data_present = true;
                                break;
                            }
                        }
                        if (!data_present && !check_ti->name().empty()) {
                            data_present = fs::exists(fs::path(opts.save_path) / check_ti->name(), fec);
                        }
                    }

                    if (data_present) {
                        params = std::move(resumed);
                        resumed_from_state = true;
                        log_event("Resuming download from saved state.");
                    } else {
                        // User deleted the partial files or switched save folder: start completely fresh
                        fs::remove(resume_file_path, fec);
                        resumed_from_state = false;
                        log_event("Previous files not found — starting fresh.");
                    }
                } else {
                    log_event("Ignoring unreadable resume file.");
                }
            }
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
                verify_metadata_and_select_files();
                request_resume_save();
            } else if (auto* sr = lt::alert_cast<lt::save_resume_data_alert>(a)) {
                if (!completed && !resume_file_path.empty()) {
                    auto buf = lt::write_resume_data_buf(sr->params);
                    if (write_file_atomic(resume_file_path, buf)) {
                        last_resume_save = std::chrono::steady_clock::now();
                    }
                }
                resume_saved_ack = true;
            } else if (lt::alert_cast<lt::save_resume_data_failed_alert>(a)) {
                resume_saved_ack = true;
            } else if (auto* tr = lt::alert_cast<lt::tracker_error_alert>(a)) {
                log_event("Tracker warning: " + tr->error.message());
            } else if (lt::alert_cast<lt::torrent_finished_alert>(a)) {
                on_download_finished();
            } else if (auto* err = lt::alert_cast<lt::torrent_error_alert>(a)) {
                error_message = err->error.message();
                running = false;
            }
        }
    }
};

TorrentEngine::TorrentEngine(const EngineOptions& opts) : impl_(std::make_unique<Impl>(opts)) {
    install_signal_handlers();
}

TorrentEngine::~TorrentEngine() {
    stop();
}

bool TorrentEngine::start() {
    if (!impl_) return false;
    if (!impl_->add_source()) return false;
    if (impl_->th.torrent_file() && !impl_->verify_metadata_and_select_files()) {
        std::cout << "\nCancelled.\n";
        return false;
    }
    return true;
}

bool TorrentEngine::loop() {
    using namespace std::chrono_literals;
    auto fallback_start_time = std::chrono::steady_clock::now();

    TerminalInput term_in;
    term_in.enable();
    impl_->active_term = &term_in;

    // Enter alternate screen buffer so live redraws NEVER repeat into scrollback
    ui::enterAltScreen();
    bool force_redraw = true;
    auto last_draw = std::chrono::steady_clock::now() - 2s;
    const ui::ColorMode color_mode = ui::detectColorMode();

    // The bar and piece map move with every frame. Speeds, ETA and the peer table change
    // once a second, which keeps the numbers readable.
    const bool live_screen = ui::stdoutIsTty();
    auto last_tick = last_draw;
    ui::DownloadStats slow;
    std::vector<ui::PeerInfo> peer_rows;

    while (impl_->running && !g_sigint) {
        // 1) Process live keyboard controls (non-blocking 100ms poll)
        KeyEvent ev = term_in.poll_key(force_redraw ? 0 : (live_screen && !impl_->seeding && !impl_->user_paused ? kFrameMs : 100));
        if (ev.type == KeyType::Char) {
            char c = static_cast<char>(std::tolower(static_cast<unsigned char>(ev.ch)));
            if (c == 'p') {
                if (impl_->user_paused) {
                    impl_->resume_torrent();
                    impl_->log_event(impl_->seeding ? "Resumed seeding." : "Resumed download.");
                } else {
                    impl_->pause_torrent();
                    impl_->log_event(impl_->seeding ? "Paused seeding." : "Paused download.");
                }
                force_redraw = true;
            } else if (c == 'v') {
                impl_->opts.show_peers = !impl_->opts.show_peers;
                force_redraw = true;
            } else if (c == 's' && impl_->opts.show_peers) {
                impl_->peer_sort_mode = (impl_->peer_sort_mode + 1) % 3;
                impl_->log_event(std::string("Sorted peers by: ") + impl_->peer_sort_label());
                force_redraw = true;
            } else if (ev.ch == '+' || ev.ch == '=') {
                int bps = impl_->active_limit_bps();
                if (bps <= 0) {
                    impl_->log_event(impl_->limit_name() + " is already unlimited.");
                } else {
                    impl_->set_active_limit_bps(bps + 250000); // +2 Mbps
                    impl_->log_event(impl_->limit_name() + " raised to " +
                                     format_mbps_limit(static_cast<double>(bps + 250000) / 125000.0));
                }
                force_redraw = true;
            } else if (ev.ch == '-' || ev.ch == '_') {
                int bps = impl_->active_limit_bps();
                int next_bps = (bps <= 0) ? 1250000 // Start capping at 10 Mbps
                                          : std::max(125000, bps - 250000); // Min 1 Mbps
                impl_->set_active_limit_bps(next_bps);
                impl_->log_event(impl_->limit_name() + " set to " +
                                 format_mbps_limit(static_cast<double>(next_bps) / 125000.0));
                force_redraw = true;
            } else if (c == '0') {
                impl_->set_active_limit_bps(0);
                impl_->log_event(impl_->limit_name() + " set to unlimited.");
                force_redraw = true;
            } else if (c == 'q') {
                impl_->quit_requested = true;
                impl_->running = false;
                break;
            }
        }

        // 2) Drain libtorrent alerts
        std::vector<lt::alert*> alerts;
        impl_->ses->pop_alerts(&alerts);
        if (!alerts.empty()) impl_->handle_alerts(alerts);
        if (!impl_->running || g_sigint) break;

        // Also catch metadata availability even if alert arrived early
        if (impl_->th.is_valid() && impl_->th.torrent_file() && !impl_->metadata_checked) {
            if (!impl_->verify_metadata_and_select_files()) break;
            force_redraw = true;
        }

        // Periodic checkpoint every 30s so abrupt shutdowns lose minimal progress
        if (!impl_->completed && impl_->th.is_valid() && impl_->th.torrent_file() &&
            std::chrono::steady_clock::now() - impl_->last_resume_save >= 30s) {
            impl_->request_resume_save();
            impl_->last_resume_save = std::chrono::steady_clock::now();
        }

        // 3) Redraw many times a second while downloading, once a second when little
        //    changes, and immediately after a keypress
        auto now = std::chrono::steady_clock::now();
        const bool fast = live_screen && !impl_->seeding && !impl_->user_paused;
        const auto interval = fast ? std::chrono::milliseconds(kFrameMs) : std::chrono::milliseconds(1000);
        if (!force_redraw && (now - last_draw < interval)) {
            continue;
        }
        const bool tick = (now - last_tick >= 1s);
        const bool refresh_peers = tick || force_redraw;
        if (tick) last_tick = now;
        force_redraw = false;
        last_draw = now;

        lt::torrent_status s;
        if (impl_->th.is_valid()) {
            lt::status_flags_t what = lt::status_flags_t::all();
            if (impl_->opts.show_peers) what &= ~lt::torrent_handle::query_pieces;
            s = impl_->th.status(what);
            if (s.is_finished) impl_->on_download_finished(); // in case the alert was missed
            if (!impl_->running) break;
        }

        ui::beginFrame();

        if (impl_->th.is_valid()) {
            // Smooth download speed for a steady ETA (EMA)
            double cur_bps = static_cast<double>(s.download_rate);
            if (!tick) {
                // keep the once-a-second average
            } else if (cur_bps > 0.0) {
                impl_->smoothed_down_bps = (impl_->smoothed_down_bps <= 0.0)
                                               ? cur_bps
                                               : (0.7 * impl_->smoothed_down_bps + 0.3 * cur_bps);
            } else {
                impl_->smoothed_down_bps *= 0.5;
            }

            long long remaining_bytes = static_cast<long long>(s.total_wanted) -
                                        static_cast<long long>(s.total_wanted_done);
            int eta_seconds = -1;
            if (!s.is_finished && !impl_->user_paused && remaining_bytes > 0 && impl_->smoothed_down_bps > 100.0) {
                eta_seconds = static_cast<int>(static_cast<double>(remaining_bytes) / impl_->smoothed_down_bps);
            }

            std::string name = s.name;
            if (name.empty() && impl_->th.torrent_file()) name = impl_->th.torrent_file()->name();
            if (name.empty()) name = "(fetching metadata)";

            ui::DownloadStats stats;
            stats.name = name;
            stats.state = state_to_label(s, impl_->user_paused);
            if (s.state == lt::torrent_status::checking_files ||
                s.state == lt::torrent_status::checking_resume_data) {
                stats.progress_percent = std::clamp(static_cast<double>(s.progress) * 100.0, 0.0, 100.0);
            } else if (s.total_wanted > 0) {
                stats.progress_percent = std::clamp(
                    100.0 * static_cast<double>(s.total_wanted_done) / static_cast<double>(s.total_wanted),
                    0.0, 100.0);
            } else {
                stats.progress_percent = 0.0;
            }
            stats.done_bytes = static_cast<long long>(s.total_wanted_done);
            stats.total_bytes = static_cast<long long>(s.total_wanted);
            if (tick) {
                slow.down_kBps = static_cast<double>(s.download_rate) / 1024.0;
                slow.up_kBps = static_cast<double>(s.upload_rate) / 1024.0;
                slow.eta_seconds = eta_seconds;
                slow.seeders = s.num_seeds;
                slow.peers = s.num_peers;
            }
            stats.down_kBps = slow.down_kBps;
            stats.up_kBps = slow.up_kBps;
            stats.eta_seconds = slow.eta_seconds;
            stats.seeders = slow.seeders;
            stats.peers = slow.peers;
            stats.dlimit_bps = impl_->opts.dlimit_bps;
            stats.ulimit_bps = impl_->opts.ulimit_bps;
            stats.seeding = impl_->seeding;
            stats.uploaded_bytes = static_cast<long long>(s.all_time_upload);
            if (impl_->seeding) {
                stats.seeding_seconds = std::chrono::duration_cast<std::chrono::seconds>(
                    now - impl_->finished_time).count();
            }

            ui::showDownloadStatus(stats);

            // Budget terminal height so header + progress bar NEVER scroll off the top
            const TerminalSize term = get_terminal_size();
            int term_rows = term.rows;
            int max_events = (term_rows < 24) ? 2 : 4;
            if (!impl_->opts.show_peers && term_rows < 30) max_events = 0; // the map needs the room
            int event_lines = (impl_->event_log.empty() || max_events == 0)
                                  ? 0
                                  : (2 + std::min(static_cast<int>(impl_->event_log.size()), max_events));
            // Banner(1) + Progress block(9) + Events + Controls(2) + Peer header/blank/more(5)
            int fixed_rows = 1 + 9 + event_lines + 2 + 5;
            int max_peer_rows = std::clamp(term_rows - fixed_rows, 0, 20);

            if (impl_->opts.show_peers) {
                if (refresh_peers) {
                    std::vector<lt::peer_info> peers;
                    impl_->th.get_peer_info(peers);
                    std::vector<ui::PeerInfo> out;
                    out.reserve(peers.size());
                    for (auto const& p : peers) {
                        ui::PeerInfo pi;
                        const lt::tcp::endpoint endpoint = peer_endpoint(p);
                        pi.ip = endpoint.address().to_string();
                        pi.port = endpoint.port();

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
                        pi.choked = static_cast<bool>(p.flags & lt::peer_info::choked);
                        pi.interested = static_cast<bool>(p.flags & lt::peer_info::interesting);
                        out.push_back(pi);
                    }

                    if (impl_->peer_sort_mode == 1) {
                        std::sort(out.begin(), out.end(), [](const ui::PeerInfo& a, const ui::PeerInfo& b) {
                            return a.progress > b.progress;
                        });
                    } else if (impl_->peer_sort_mode == 2) {
                        std::sort(out.begin(), out.end(), [](const ui::PeerInfo& a, const ui::PeerInfo& b) {
                            return a.up_kBps > b.up_kBps;
                        });
                    } else {
                        std::sort(out.begin(), out.end(), [](const ui::PeerInfo& a, const ui::PeerInfo& b) {
                            return a.down_kBps > b.down_kBps;
                        });
                    }
                    peer_rows = std::move(out);
                }
                ui::showPeers(peer_rows, max_peer_rows);
            } else {
                // Banner(1) + Progress block(9) + Events + Controls(2) + Map header
                int map_rows = term_rows - (1 + 9 + event_lines + 2 + ui::kPieceMapHeaderRows);
                std::vector<ui::MapPiece> pieces;
                if (ui::pieceMapFits(term.cols, map_rows)) pieces = impl_->collect_pieces(s, tick);
                std::cout << ui::renderPieceMap(pieces, term.cols, map_rows, color_mode);
            }

            ui::showEventLog(impl_->event_log, max_events);

            impl_->print_live_controls();
            ui::endFrame();
        } else {
            ui::DownloadStats stats;
            stats.name = "(waiting for metadata)";
            stats.state = "Fetching metadata";
            stats.dlimit_bps = impl_->opts.dlimit_bps;
            stats.ulimit_bps = impl_->opts.ulimit_bps;
            ui::showDownloadStatus(stats);
            ui::showEventLog(impl_->event_log);
            impl_->print_live_controls();
            ui::endFrame();
        }
    }

    term_in.restore();
    impl_->active_term = nullptr;
    ui::leaveAltScreen();

    ui::shutdown();
    const bool failed = !impl_->error_message.empty();
    if (failed) {
        std::cerr << "\nError: " << impl_->error_message << "\n";
    }
    if (impl_->completed) {
        std::cout << "\nDownload complete. Saved to: " << impl_->opts.save_path << "\n";
        impl_->print_final_summary(fallback_start_time);
        const bool was_seeding = impl_->seeding;
        impl_->cleanup_temp_files();
        std::cout << (was_seeding ? "\nStopped seeding. " : "\n") << "No record of this torrent was kept.\n";
    } else {
        impl_->flush_resume_on_exit();
        if (!failed && !impl_->resume_file_path.empty() && impl_->th.is_valid() && impl_->th.torrent_file()) {
            std::cout << "\nStopped safely. Progress saved — re-run the same torrent to resume.\n"
                      << "Partial files: " << impl_->opts.save_path << "\n";
        } else if (!failed) {
            std::cout << "\nCancelled. Nothing was downloaded.\n";
        }
    }
    return !failed;
}

void TorrentEngine::stop() {
    if (!impl_) return;
    impl_->running = false;
    if (impl_->ses) impl_->ses.reset();
}
