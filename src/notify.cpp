#include "notify.h"

#if !defined(_WIN32)
#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
#include <cstdlib>
#include <string>
#include <vector>

extern char** environ;

namespace {

bool spawn_detached_or_wait(const char* prog, std::vector<std::string>& args) {
    std::vector<char*> argv;
    argv.reserve(args.size() + 1);
    for (auto& a : args) {
        argv.push_back(a.data());
    }
    argv.push_back(nullptr);

    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_addopen(&actions, STDOUT_FILENO, "/dev/null", O_WRONLY, 0);
    posix_spawn_file_actions_addopen(&actions, STDERR_FILENO, "/dev/null", O_WRONLY, 0);

    pid_t pid = 0;
    int rc = posix_spawnp(&pid, prog, &actions, nullptr, argv.data(), environ);
    posix_spawn_file_actions_destroy(&actions);
    if (rc != 0) {
        return false;
    }
    int status = 0;
    waitpid(pid, &status, 0);
    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

} // namespace
#endif

void notify_download_finished() {
#if defined(__APPLE__)
    std::string script = "display notification \"Your download is complete.\" with title \"tor_to_me\"";
    std::vector<std::string> args = {"osascript", "-e", script};
    spawn_detached_or_wait("osascript", args);
#elif !defined(_WIN32)
    // Skip silently if there is no graphical session or notify-send is unavailable
    const char* display = std::getenv("DISPLAY");
    const char* wayland = std::getenv("WAYLAND_DISPLAY");
    if ((!display || !*display) && (!wayland || !*wayland)) {
        return;
    }
    std::vector<std::string> args = {"notify-send", "--icon=tor_to_me", "tor_to_me", "Your download is complete."};
    spawn_detached_or_wait("notify-send", args);
#endif
}
