#include "terminal_input.h"

#if defined(_WIN32)
#include <conio.h>
#include <io.h>
#include <stdio.h>
#include <windows.h>
#include <csignal>
#else
#include <poll.h>
#include <termios.h>
#include <unistd.h>
#include <cstring>
#include <type_traits>

static_assert(sizeof(termios) <= 128, "orig_state_ buffer too small for struct termios");
#endif

bool TerminalInput::is_tty() {
#if defined(_WIN32)
    return _isatty(_fileno(stdin)) != 0;
#else
    return isatty(STDIN_FILENO) != 0;
#endif
}

TerminalInput::TerminalInput() = default;

TerminalInput::~TerminalInput() {
    restore();
}

bool TerminalInput::enable() {
#if defined(_WIN32)
    if (active_) return true;
    if (!is_tty()) return false;
    active_ = true;
    return true;
#else
    if (active_) return true;
    if (!is_tty()) return false;

    termios orig{};
    if (tcgetattr(STDIN_FILENO, &orig) != 0) return false;
    std::memcpy(orig_state_, &orig, sizeof(orig));
    has_saved_ = true;

    termios raw = orig;
    // Non-canonical, no echo, keep ISIG so Ctrl+C still triggers SIGINT
    raw.c_lflag &= static_cast<tcflag_t>(~(ICANON | ECHO));
    raw.c_cc[VMIN] = 0;
    raw.c_cc[VTIME] = 0;

    if (tcsetattr(STDIN_FILENO, TCSANOW, &raw) != 0) {
        has_saved_ = false;
        return false;
    }
    active_ = true;
    return true;
#endif
}

void TerminalInput::restore() {
#if defined(_WIN32)
    active_ = false;
#else
    if (active_ && has_saved_) {
        termios orig{};
        std::memcpy(&orig, orig_state_, sizeof(orig));
        tcsetattr(STDIN_FILENO, TCSANOW, &orig);
        active_ = false;
        has_saved_ = false;
    }
#endif
}

KeyEvent TerminalInput::poll_key(int timeout_ms) {
#if defined(_WIN32)
    if (!active_) return {};
    int waited = 0;
    while (!_kbhit()) {
        if (waited >= timeout_ms) return {};
        int step = (timeout_ms - waited < 10) ? (timeout_ms - waited) : 10;
        Sleep(static_cast<DWORD>(step));
        waited += step;
    }

    int ch = _getch();
    if (ch == 3) { // Ctrl+C can arrive as a plain character on Windows
        std::raise(SIGINT);
        return {};
    }
    if (ch == 0 || ch == 224) {
        if (_kbhit()) {
            int code = _getch();
            if (code == 72) return {KeyType::Up, 0};
            if (code == 80) return {KeyType::Down, 0};
        }
        return {};
    }
    if (ch == '\r' || ch == '\n') return {KeyType::Enter, static_cast<char>(ch)};
    if (ch == ' ') return {KeyType::Space, ' '};
    if (ch == 27) return {KeyType::Escape, 27};
    return {KeyType::Char, static_cast<char>(ch)};
#else
    if (!active_) return {};

    pollfd pfd{};
    pfd.fd = STDIN_FILENO;
    pfd.events = POLLIN;
    int rc = poll(&pfd, 1, timeout_ms);
    if (rc <= 0 || !(pfd.revents & POLLIN)) {
        return {};
    }

    char c = 0;
    if (read(STDIN_FILENO, &c, 1) != 1) {
        return {};
    }

    if (c == '\r' || c == '\n') {
        return {KeyType::Enter, c};
    }
    if (c == ' ') {
        return {KeyType::Space, c};
    }
    if (c == '\033') {
        // Check if this is an arrow-key escape sequence (ESC [ A / B)
        pollfd seq_pfd{};
        seq_pfd.fd = STDIN_FILENO;
        seq_pfd.events = POLLIN;
        if (poll(&seq_pfd, 1, 25) > 0 && (seq_pfd.revents & POLLIN)) {
            char seq[2]{};
            if (read(STDIN_FILENO, &seq[0], 1) == 1 && seq[0] == '[') {
                if (poll(&seq_pfd, 1, 25) > 0 && (seq_pfd.revents & POLLIN)) {
                    if (read(STDIN_FILENO, &seq[1], 1) == 1) {
                        if (seq[1] == 'A') return {KeyType::Up, 0};
                        if (seq[1] == 'B') return {KeyType::Down, 0};
                    }
                }
            }
        }
        return {KeyType::Escape, c};
    }

    return {KeyType::Char, c};
#endif
}
