#include <boost/program_options.hpp>
#include <iostream>

#include "config.h"
#include "torrent_engine.h"
#include "ui.h"

namespace po = boost::program_options;

int main(int argc, char* argv[]) {
    // Options
    po::options_description desc("TorToMe options");
    desc.add_options()
        ("help,h", "Show help")
        ("url,u", po::value<std::string>()->value_name("MAGNET")->default_value(""), "Magnet link (interactive prompt if omitted)")
        ("ulimit", po::value<int>()->default_value(0), "Upload limit (kB/s)")
        ("dlimit", po::value<int>()->default_value(0), "Download limit (kB/s)")
        ("path,p", po::value<std::string>()->default_value(""), "Download path (defaults to Downloads folder)")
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

    std::string magnet_uri = vm["url"].as<std::string>();
    std::string user_path = vm["path"].as<std::string>();
    std::string default_download_path = detect_downloads_dir();

    bool has_peer_flag = vm.count("verbose") > 0 || vm.count("no-peers") > 0;
    bool interactive = magnet_uri.empty() || user_path.empty();
    bool prompted_url = false;
    bool show_peers = vm.count("no-peers") == 0; // verbose peer list on by default

    if (interactive) {
        ui::init();
    }

    if (magnet_uri.empty()) {
        prompted_url = true;
        magnet_uri = ui::promptMagnetLink();
        if (magnet_uri.empty()) {
            std::cout << "Cancelled.\n";
            return 0;
        }
    }

    std::string chosen_path = user_path;
    if (chosen_path.empty()) {
        long long free_bytes = get_free_space_bytes(default_download_path);
        chosen_path = ui::promptDownloadPath(default_download_path, free_bytes, prompted_url);
        if (chosen_path.empty()) {
            std::cout << "Cancelled.\n";
            return 0;
        }
    }

    if (interactive && !has_peer_flag) {
        int peer_choice = ui::promptShowPeers(prompted_url);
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

    EngineOptions opts;
    opts.magnet_uri = magnet_uri;
    opts.save_path = download_path;
    opts.ulimit_kBps = vm["ulimit"].as<int>();
    opts.dlimit_kBps = vm["dlimit"].as<int>();
    opts.verbose = show_peers;

    TorrentEngine engine(opts);
    if (!engine.start()) return 1;
    engine.loop();
    return 0;
}
