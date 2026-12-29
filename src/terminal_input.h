#ifndef TERMINAL_INPUT_H
#define TERMINAL_INPUT_H

enum class KeyType {
    None,
    Char,
    Up,
    Down,
    Enter,
    Space,
    Escape
};

struct KeyEvent {
    KeyType type = KeyType::None;
    char ch = 0;
};

// RAII non-blocking terminal input helper (POSIX termios on Linux/macOS).
// Safely restores terminal settings on destruction or explicit restore().
// Keeps ISIG enabled so Ctrl+C continues to work identically on Linux & macOS.
class TerminalInput {
public:
    TerminalInput();
    ~TerminalInput();

    TerminalInput(const TerminalInput&) = delete;
    TerminalInput& operator=(const TerminalInput&) = delete;

    static bool is_tty();

    bool enable();
    void restore();
    bool is_active() const { return active_; }

    // Wait up to timeout_ms for a keypress; returns KeyType::None on timeout.
    KeyEvent poll_key(int timeout_ms);

private:
    bool active_ = false;
#if !defined(_WIN32)
    // Opaque storage matching termios without leaking <termios.h> into headers
    alignas(8) unsigned char orig_state_[128]{};
    bool has_saved_ = false;
#endif
};

#endif // TERMINAL_INPUT_H
