#ifndef TERMINAL_SIZE_H
#define TERMINAL_SIZE_H

struct TerminalSize {
    int cols = 80;
    int rows = 24;
};

// Current size of the terminal window, or 80x24 if it is unknown (e.g. piped output)
TerminalSize get_terminal_size();

#endif // TERMINAL_SIZE_H
