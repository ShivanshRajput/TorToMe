#!/bin/sh
# Installs tor_to_me on Linux and macOS:
#   curl -fsSL https://raw.githubusercontent.com/ShivanshRajput/TorToMe/main/install.sh | sh
#
# It installs the build tools and libraries if they are missing (using your system's
# package manager), builds the app, and copies it to ~/.local. To change the location:
#   curl -fsSL <same link> | PREFIX=/some/folder sh
set -eu

REPO_URL="https://github.com/ShivanshRajput/TorToMe"

say() { printf '\n==> %s\n' "$*"; }
die() { printf '\nError: %s\n' "$*" >&2; exit 1; }
have() { command -v "$1" >/dev/null 2>&1; }

as_root() {
    if [ "$(id -u)" -eq 0 ]; then "$@"
    elif have sudo; then sudo "$@"
    else die "need root to run: $*"
    fi
}

install_deps() {
    if [ "$(uname -s)" = Darwin ]; then
        have brew || die "Homebrew is required. Install it from https://brew.sh and run this again."
        brew install cmake pkg-config boost libtorrent-rasterbar
    elif have apt-get; then
        as_root apt-get update
        as_root apt-get install -y build-essential cmake pkg-config \
            libboost-program-options-dev libtorrent-rasterbar-dev
    elif have dnf; then
        as_root dnf install -y gcc-c++ make cmake pkgconf boost-devel rb_libtorrent-devel
    elif have pacman; then
        as_root pacman -S --needed --noconfirm base-devel cmake boost libtorrent-rasterbar ||
            die "pacman failed. Update your system with 'sudo pacman -Syu' and run this again."
    else
        die "no supported package manager found (apt, dnf, pacman or brew). See $REPO_URL for Docker and manual steps."
    fi
}

configure() {
    rm -rf "$tmp/build"
    cmake -S "$src" -B "$tmp/build" -DCMAKE_BUILD_TYPE=Release >"$tmp/configure.log" 2>&1
}

main() {
    case "$(uname -s)" in
        Linux|Darwin) ;;
        *) die "this installer supports Linux and macOS only." ;;
    esac
    prefix="${PREFIX:-$HOME/.local}"

    tmp="$(mktemp -d)"
    trap 'rm -rf "$tmp"' EXIT
    trap 'exit 130' INT TERM

    # TOR_TO_ME_SRC lets CI install from a local copy instead of downloading
    src="${TOR_TO_ME_SRC:-}"
    if [ -z "$src" ]; then
        say "Downloading tor_to_me"
        src="$tmp/src"
        mkdir "$src"
        curl -fsSL "$REPO_URL/archive/refs/heads/main.tar.gz" -o "$tmp/src.tar.gz"
        tar -xzf "$tmp/src.tar.gz" -C "$src" --strip-components=1
    fi

    say "Checking for the required tools and libraries"
    if ! configure; then
        say "Some are missing, installing them (you may be asked for your password)"
        install_deps
        configure || { cat "$tmp/configure.log" >&2; die "could not set up the build."; }
    fi

    say "Building (this can take a minute)"
    cmake --build "$tmp/build" -j2
    cmake --install "$tmp/build" --prefix "$prefix" >/dev/null
    # The app menu may not search this folder for programs, so give it the full path
    menu="$prefix/share/applications/tor_to_me.desktop"
    if [ -f "$menu" ]; then
        grep -v '^Exec=' "$menu" >"$tmp/menu"
        printf 'Exec="%s"\n' "$prefix/bin/tor_to_me" >>"$tmp/menu"
        cat "$tmp/menu" >"$menu"
    fi
    "$prefix/bin/tor_to_me" --help >/dev/null || die "the installed app does not start."

    say "Installed: $prefix/bin/tor_to_me"
    case ":$PATH:" in
        *":$prefix/bin:"*) printf 'Start it with:\n\n    tor_to_me\n\n' ;;
        *) printf 'Start it with:\n\n    %s\n\n' "$prefix/bin/tor_to_me"
           printf 'To start it by typing just tor_to_me, add this line to your ~/.bashrc or ~/.zshrc:\n\n'
           printf '    export PATH="%s:$PATH"\n\n' "$prefix/bin" ;;
    esac
}

# Everything runs from here, so a partly downloaded script does nothing
main
