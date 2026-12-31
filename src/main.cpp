#include <boost/program_options.hpp>
#include <iostream>

#include "config.h"
#include "terminal_input.h"
#include "torrent_engine.h"
#include "ui.h"

namespace po = boost::program_options;

static int run(int argc, char* argv[]) {
    po::options_description desc("tor_to_me options");
    desc.add_options()
        ("help,h", "Show help")
        ("version", "Show the version")
        ("url,u", po::value<std::string>()->value_name("SOURCE")->default_value(""), "Magnet link or path to a .torrent file")
        ("ulimit", po::value<int>()->default_value(0), "Upload limit (kB/s, 0 = unlimited)")
        ("dlimit", po::value<int>()->default_value(0), "Download limit (kB/s, 0 = unlimited)")
        ("path,p", po::value<std::string>()->default_value(""), "Download path (defaults to Downloads folder)")
        ("verbose,v", "Show live peer list (default: on)")
        ("no-peers", "Hide live peer list")
        ("no-seed", "Exit when the download finishes instead of seeding")
        ("accept-notice", "Accept the legal notice without prompting (for scripts)");

    po::variables_map vm;
    try {
        po::store(po::parse_command_line(argc, argv, desc), vm);

        if (vm.count("help")) {
            std::cout << desc << '\n';
            return 0;
        }

        if (vm.count("version")) {
            std::cout << "TorToMe " << TOR_TO_ME_VERSION << '\n';
            return 0;
        }

        po::notify(vm);
    } catch (const std::exception& e) {
        std::cerr << "Arg error: " << e.what() << "\n\n" << desc << '\n';
        return 1;
    }

    std::string source_arg = vm["url"].as<std::string>();
    std::string user_path = vm["path"].as<std::string>();
    std::string default_download_path = detect_downloads_dir();

    bool has_peer_flag = vm.count("verbose") > 0 || vm.count("no-peers") > 0;
    bool interactive = source_arg.empty() || user_path.empty();
    bool prompted_source = false;
    bool show_peers = vm.count("no-peers") == 0;

    if (interactive) {
        ui::init();
    }

    // Nothing touches the network until the legal notice has been accepted
    if (!is_notice_accepted()) {
        if (vm.count("accept-notice") == 0) {
            if (!TerminalInput::is_tty()) {
                std::cerr << "The legal notice has not been accepted yet. Read \"Legal Notice & Disclaimer\" in the\n"
                             "README, then run tor_to_me in a terminal or pass --accept-notice.\n";
                return 1;
            }
            if (!ui::promptLegalNotice()) {
                std::cout << "Notice not accepted. Nothing was downloaded.\n";
                return 0;
            }
        }
        if (!save_notice_accepted()) {
            std::cerr << "Warning: could not remember your choice, so the notice will be shown again next time.\n";
        }
    }

    if (source_arg.empty()) {
        prompted_source = true;
        source_arg = ui::promptTorrentSource();
        if (source_arg.empty()) {
            std::cout << "Cancelled.\n";
            return 0;
        }
    } else if (source_arg.rfind("magnet:?", 0) != 0) {
        std::string expanded = expand_user_path(source_arg);
        if (is_existing_torrent_file(expanded)) {
            source_arg = expanded;
        }
    }

    std::string chosen_path = user_path;
    if (chosen_path.empty()) {
        long long free_bytes = get_free_space_bytes(default_download_path);
        chosen_path = ui::promptDownloadPath(default_download_path, free_bytes, prompted_source);
        if (chosen_path.empty()) {
            std::cout << "Cancelled.\n";
            return 0;
        }
    }

    if (interactive && !has_peer_flag) {
        int peer_choice = ui::promptShowPeers(prompted_source, true);
        if (peer_choice < 0) {
            std::cout << "Cancelled.\n";
            return 0;
        }
        show_peers = (peer_choice == 1);
    }

    std::string download_path = get_download_path(chosen_path, default_download_path);
    if (download_path.empty()) {
        return 1;
    }
    std::cout << "\nDownload path: " << download_path << '\n';

    if (!check_space(download_path, 0)) {
        return 1;
    }

    int dlimit_kbps = vm["dlimit"].as<int>();
    int ulimit_kbps = vm["ulimit"].as<int>();

    EngineOptions opts;
    opts.source = source_arg;
    opts.save_path = download_path;
    opts.dlimit_bps = dlimit_kbps > 0 ? dlimit_kbps * 1024 : 0; // default unlimited
    opts.ulimit_bps = ulimit_kbps > 0 ? ulimit_kbps * 1024 : 0; // default unlimited
    opts.verbose = show_peers;
    opts.notify_on_finish = true;
    // Without a terminal nobody could see or stop the seeding, so exit when finished
    opts.seed_after_finish = vm.count("no-seed") == 0 && TerminalInput::is_tty() && ui::stdoutIsTty();

    TorrentEngine engine(opts);
    if (!engine.start()) return 1;
    return engine.loop() ? 0 : 1;
}

int main(int argc, char* argv[]) {
    int code = run(argc, argv);
    ui::waitBeforeWindowCloses();
    return code;
}
