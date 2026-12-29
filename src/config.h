#ifndef CONFIG_H
#define CONFIG_H

#include <string>

std::string detect_downloads_dir();
std::string expand_user_path(const std::string& raw_path);
bool is_existing_torrent_file(const std::string& raw_path);
long long get_free_space_bytes(const std::string& path);
std::string get_download_path(const std::string& user_path, const std::string& default_path);
bool check_space(const std::string& path, long long required_bytes);

#endif // CONFIG_H
