#!/bin/sh
# Removes tor_to_me from Linux and macOS:
#   curl -fsSL https://raw.githubusercontent.com/ShivanshRajput/TorToMe/main/uninstall.sh | sh
#
# It removes the app, however it was installed (install.sh, .deb, .rpm or your own build),
# and its saved data: progress of unfinished downloads and the accepted notice.
# It never touches your downloaded files, or the libraries, which other apps may use.
#
# Options, placed before "sh":
#   KEEP_DATA=1           keep the saved data, for example to reinstall later
#   PREFIX=/some/folder   the folder given to install.sh, if you changed it
set -eu

say() { printf '%s\n' "$*"; }
die() { printf '\nError: %s\n' "$*" >&2; exit 1; }
have() { command -v "$1" >/dev/null 2>&1; }

as_root() {
    if [ "$(id -u)" -eq 0 ]; then "$@"
    elif have sudo; then sudo "$@"
    else die "need root to run: $*"
    fi
}

removed=0

# Removes one file or folder, if it exists. Asks for root only if it is needed.
remove() {
    [ -e "$1" ] || [ -L "$1" ] || return 0
    if [ -w "$(dirname "$1")" ]; then rm -rf "$1"; else as_root rm -rf "$1"; fi
    say "  Removed $1"
    removed=1
}

# Removes the app, its docs, app menu entry and logo from one install folder
remove_app() {
    remove "$1/bin/tor_to_me"
    remove "$1/share/doc/tor_to_me"
    remove "$1/share/applications/tor_to_me.desktop"
    for icon in "$1"/share/icons/hicolor/*/apps/tor_to_me.png; do
        remove "$icon"
    done
}

main() {
    case "$(uname -s)" in
        Linux) data="${XDG_STATE_HOME:-${HOME:?}/.local/state}/tor_to_me" ;;
        Darwin) data="${HOME:?}/Library/Caches/tor_to_me" ;;
        *) die "this script supports Linux and macOS only. On Windows, use Settings > Apps." ;;
    esac

    # A running app would save its data again when it closes
    if have pgrep && pgrep -u "$(id -u)" -x tor_to_me >/dev/null; then
        die "tor_to_me is running. Close it with q, then run this again."
    fi

    say "Uninstalling tor_to_me"

    if have dpkg-query && dpkg-query -W -f '${Status}' tor-to-me 2>/dev/null | grep -q ' installed$'; then
        as_root apt-get remove -y tor-to-me </dev/null
        say "  Removed the tor-to-me package"
        removed=1
    fi
    if have rpm && rpm -q tor_to_me >/dev/null 2>&1; then
        as_root dnf remove -y tor_to_me </dev/null
        say "  Removed the tor_to_me package"
        removed=1
    fi

    if [ -n "${PREFIX:-}" ]; then
        remove_app "$PREFIX"
    else
        for prefix in "$HOME/.local" /usr/local; do
            remove_app "$prefix"
        done
    fi

    if [ -z "${KEEP_DATA:-}" ]; then
        remove "$data"
    elif [ -e "$data" ]; then
        say "  Kept $data"
    fi

    if [ "$removed" -eq 0 ]; then
        say "Nothing to remove: tor_to_me was not found."
    else
        say "Done. Your downloaded files were not touched."
    fi

    left="$(command -v tor_to_me || true)"
    if [ -n "$left" ]; then
        say "Another copy is still installed at $left"
        say "If you chose that folder yourself, run this again with PREFIX set to it (without /bin)."
    fi
}

# Everything runs from here, so a partly downloaded script does nothing
main
