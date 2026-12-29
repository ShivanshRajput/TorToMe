#ifndef APP_CONFIG_H
#define APP_CONFIG_H

#include <string>

struct AppConfig {
    std::string default_download_path;
    double default_dlimit_mbps = 0.0; // 0 = unlimited
    double default_ulimit_mbps = 0.0; // 0 = unlimited
    bool show_peers_default = true;
    bool notify_on_finish = true;
};

std::string get_config_dir();
std::string get_config_file_path();
std::string get_state_dir();
std::string get_resume_dir();

bool config_exists();
AppConfig load_app_config();
bool save_app_config(const AppConfig& cfg);

// Convert megabits/sec (Mbps) to bytes/sec (1 Mbps = 125,000 B/s; 0 = unlimited)
int mbps_to_bps(double mbps);
std::string format_mbps_limit(double mbps);

#endif // APP_CONFIG_H
