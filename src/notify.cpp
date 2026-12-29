#include "notify.h"

#if !defined(_WIN32)
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
#include <cstdlib>
#include <string>
#include <vector>

extern char** environ;

namespace {

// Escape a string for embedding safely inside an AppleScript double-quoted literal
std::string escape_applescript(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) {
        if (c == '\\' || c == '"') {
            out.push_back('\\');
            out.push_back(c);
        } else if (c == '\n' || c == '\r') {
            out.push_back(' ');
        } else {
            out.push_back(c);
        }
    }
    return out;
}

bool spawn_detached_or_wait(const char* prog, std::vector<std::string>& args) {
    std::vector<char*> argv;
    argv.reserve(args.size() + 1);
    for (auto& a : args) {
        argv.push_back(a.data());
    }
    argv.push_back(nullptr);

    pid_t pid = 0;
    int rc = posix_spawnp(&pid, prog, nullptr, nullptr, argv.data(), environ);
    if (rc != 0) {
        return false;
    }
    int status = 0;
    waitpid(pid, &status, 0);
    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

} // namespace
#endif

void notify_download_finished(const std::string& torrent_name, const std::string& save_path) {
#if defined(__APPLE__)
    std::string body = "Saved to " + save_path;
    std::string script = "display notification \"" + escape_applescript(body) +
                         "\" with title \"tor_to_me · Download Complete\" subtitle \"" +
                         escape_applescript(torrent_name) + "\"";
    std::vector<std::string> args = {"osascript", "-e", script};
    spawn_detached_or_wait("osascript", args);
#elif !defined(_WIN32)
    // Skip silently if there is no graphical session or notify-send is unavailable
    const char* display = std::getenv("DISPLAY");
    const char* wayland = std::getenv("WAYLAND_DISPLAY");
    if ((!display || !*display) && (!wayland || !*wayland)) {
        return;
    }
    std::string body = torrent_name + "\nSaved to: " + save_path;
    std::vector<std::string> args = {"notify-send", "tor_to_me · Download Complete", body};
    spawn_detached_or_wait("notify-send", args);
#else
    (void)torrent_name;
    (void)save_path;
#endif
}
