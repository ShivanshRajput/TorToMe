#include <boost/program_options.hpp>
#include <iostream>

#include "app_config.h"
#include "config.h"
#include "torrent_engine.h"
#include "ui.h"

namespace po = boost::program_options;

int main(int argc, char* argv[]) {
    // Options
    po::options_description desc("tor_to_me options");
    desc.add_options()
        ("help,h", "Show help")
        ("setup", "Run first-time setup to save default folder and speed limits (Mbps)")
        ("url,u", po::value<std::string>()->value_name("SOURCE")->default_value(""), "Magnet link or path to a .torrent file")
        ("ulimit", po::value<int>(), "Override upload limit (kB/s, 0 = unlimited)")
        ("dlimit", po::value<int>(), "Override download limit (kB/s, 0 = unlimited)")
        ("path,p", po::value<std::string>()->default_value(""), "Download path (defaults to saved folder / Downloads)")
        ("verbose,v", "Show live peer list (default: on)")
        ("no-peers", "Hide live peer list");

    po::variables_map vm;
    try {
        po::store(po::parse_command_line(argc, argv, desc), vm);

        if (vm.count("help")) {
            std::cout << desc << '\n';
            return 0;
        }

        po::notify(vm);
    } catch (const std::exception& e) {
        std::cerr << "Arg error: " << e.what() << "\n\n" << desc << '\n';
        return 1;
    }

    AppConfig cfg = load_app_config();
    std::string source_arg = vm["url"].as<std::string>();
    std::string user_path = vm["path"].as<std::string>();
    bool has_peer_flag = vm.count("verbose") > 0 || vm.count("no-peers") > 0;
    bool run_setup = vm.count("setup") > 0;
    bool interactive = run_setup || source_arg.empty() || user_path.empty();

    if (interactive) {
        ui::init();
    }

    // Run first-time setup automatically on first interactive launch, or when --setup is passed
    if (run_setup || (interactive && !config_exists())) {
        std::string setup_path = cfg.default_download_path.empty()
                                     ? detect_downloads_dir()
                                     : cfg.default_download_path;
        double dl_mbps = cfg.default_dlimit_mbps;
        double ul_mbps = cfg.default_ulimit_mbps;
        if (!ui::promptFirstRunSetup(setup_path, dl_mbps, ul_mbps, get_config_file_path())) {
            std::cout << "Cancelled.\n";
            return 0;
        }
        cfg.default_download_path = setup_path;
        cfg.default_dlimit_mbps = dl_mbps;
        cfg.default_ulimit_mbps = ul_mbps;
        if (save_app_config(cfg)) {
            std::cout << "\nSaved defaults to " << get_config_file_path() << "\n"
                      << "  Folder: " << cfg.default_download_path << "\n"
                      << "  Download limit: " << format_mbps_limit(cfg.default_dlimit_mbps) << "\n"
                      << "  Upload limit:   " << format_mbps_limit(cfg.default_ulimit_mbps) << "\n";
        }
        if (run_setup && source_arg.empty()) {
            return 0;
        }
    }

    std::string default_download_path = cfg.default_download_path.empty()
                                            ? detect_downloads_dir()
                                            : cfg.default_download_path;
    bool prompted_source = false;
    bool show_peers = vm.count("no-peers") ? false
                    : vm.count("verbose")  ? true
                    : cfg.show_peers_default;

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
        int peer_choice = ui::promptShowPeers(prompted_source, cfg.show_peers_default);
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

    int dlimit_bps = vm.count("dlimit") ? (vm["dlimit"].as<int>() > 0 ? vm["dlimit"].as<int>() * 1024 : 0)
                                        : mbps_to_bps(cfg.default_dlimit_mbps);
    int ulimit_bps = vm.count("ulimit") ? (vm["ulimit"].as<int>() > 0 ? vm["ulimit"].as<int>() * 1024 : 0)
                                        : mbps_to_bps(cfg.default_ulimit_mbps);

    EngineOptions opts;
    opts.source = source_arg;
    opts.save_path = download_path;
    opts.dlimit_bps = dlimit_bps;
    opts.ulimit_bps = ulimit_bps;
    opts.verbose = show_peers;
    opts.notify_on_finish = cfg.notify_on_finish;

    TorrentEngine engine(opts);
    if (!engine.start()) return 1;
    engine.loop();
    return 0;
}
