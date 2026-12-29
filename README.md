# tor_to_me — Terminal BitTorrent Client

![License](https://img.shields.io/badge/license-MIT-green) ![C++17](https://img.shields.io/badge/C%2B%2B-17-blue)

> A lightweight, interactive terminal BitTorrent client built with C++17 and `libtorrent-rasterbar`.

---

## Features

- **Interactive terminal wizard** — run `tor_to_me` with no flags to paste a magnet link or drag-and-drop a `.torrent` file, pick your download folder (auto-detects your OS `Downloads` folder), and toggle the live peer list. Download and upload speeds default to **unlimited**.
- **Magnet links & `.torrent` files** — supports both via the interactive prompt or `--url`.
- **Selective multi-file picker** — interactive checkbox TUI for multi-file torrents (`↑`/`↓` or `j`/`k`, `Space`, `a`, `n`, `Enter`, `q`).
- **Resume & auto-cleanup** — saves fast-resume state outside your `Downloads` folder across restarts (`q` / `Ctrl+C`), automatically starts fresh if you delete the partial files, and cleans up `.fastresume` / `.parts` temp files once a download completes.
- **Real status & ETA** — shows state (`Fetching metadata`, `Checking files`, `Downloading`, `Paused`, `Seeding`), smoothed ETA, seeders/peers, active speed limit, and a persistent recent-events log.
- **Post-metadata disk-space check** — verifies remaining selected bytes against free disk space and pauses with a warning if space is low.
- **Live terminal controls** — `p` pause/resume, `v` toggle peers, `s` sort peers, `+`/`-` adjust download limit (±2 Mbps), `0` unlimited, `q` or `Ctrl+C` safe exit.
- **Desktop notifications** — notifies on completion via `notify-send` (Linux) or `osascript` (macOS).
- **Speed tuning** — parallel downloading via libtorrent with DHT, LSD, UPnP, NAT-PMP, scaled `aio_threads`, and raised connection/request queue limits.

---

## Prerequisites

### Debian / Ubuntu
```bash
sudo apt update
sudo apt install -y build-essential cmake pkg-config \
  libboost-program-options-dev libtorrent-rasterbar-dev
```

### Fedora
```bash
sudo dnf install -y gcc-c++ cmake pkgconf boost-devel libtorrent-rasterbar-devel
```

### Arch Linux
```bash
sudo pacman -Syu base-devel cmake boost libtorrent-rasterbar
```

### macOS (Homebrew)
```bash
brew install cmake pkg-config boost libtorrent-rasterbar
```

---

## Build & Install

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

The compiled binary is `./build/tor_to_me`.

To install system-wide:
```bash
sudo cmake --install build
```

---

## Usage

### Interactive mode (recommended)
```bash
./build/tor_to_me
```
1. Paste a `magnet:?...` link or drag-and-drop a `.torrent` file.
2. Press Enter to use your detected `Downloads` folder (or paste a custom path).
3. Choose whether to show the live peer table (`Y` by default).
4. For multi-file torrents, use the checkbox UI to pick which files to download.

### CLI flags (non-interactive / overrides)
```bash
./build/tor_to_me --url "magnet:?xt=urn:btih:..." --path ~/Downloads --dlimit 2048 --ulimit 256
```

| Flag | Description |
| :--- | :--- |
| `-h`, `--help` | Show help |
| `-u`, `--url <SOURCE>` | Magnet link or path to a `.torrent` file |
| `-p`, `--path <DIR>` | Download folder (defaults to `Downloads`) |
| `--dlimit <kB/s>` | Override download limit in kB/s (`0` = unlimited) |
| `--ulimit <kB/s>` | Override upload limit in kB/s (`0` = unlimited) |
| `-v`, `--verbose` | Show live peer list (default: on) |
| `--no-peers` | Hide live peer list |

### Live keyboard controls (during download)

| Key | Action |
| :--- | :--- |
| `p` | Pause / Resume |
| `v` | Toggle live peer table |
| `s` | Cycle peer sort (`Down↓`, `Progress%`, `Up↑`) |
| `+` / `-` | Adjust download limit (`±2 Mbps`) |
| `0` | Reset download limit to unlimited |
| `q` or `Ctrl+C` | Save progress and exit safely (Linux & macOS) |

### Temp resume state location

| OS | Temp resume state |
| :--- | :--- |
| Linux | `~/.local/state/tor_to_me/resume/` |
| macOS | `~/Library/Caches/tor_to_me/resume/` |
| Windows | `%LOCALAPPDATA%\tor_to_me\resume\` |

---

## License

MIT License — see [LICENCE.md](LICENCE.md).
