# tor_to_me — Terminal BitTorrent Client

![License](https://img.shields.io/badge/license-MIT-green) ![C++17](https://img.shields.io/badge/C%2B%2B-17-blue)

> A lightweight, interactive terminal BitTorrent client built with C++17 and `libtorrent-rasterbar`.

> [!WARNING]
> **Only download or share files that you own, or that you have permission to download and share** (for example Linux ISOs, public-domain works, or openly licensed media).
> BitTorrent **uploads to other people while you download**, and your **IP address is visible** to them.
> Please read the [Legal Notice & Disclaimer](#legal-notice--disclaimer) before using this software.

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
sudo dnf install -y gcc-c++ cmake pkgconf boost-devel rb_libtorrent-devel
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

### Docker

```bash
docker build -t tor_to_me .
docker run --rm -it --user "$(id -u):$(id -g)" \
  -v "$HOME/Downloads:/downloads" -v tor_to_me_data:/data tor_to_me
```

Keep the default folder (`/downloads`) when asked. It is your real `Downloads` folder; files saved anywhere else are deleted with the container.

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
| `--accept-notice` | Accept the legal notice without prompting (for scripts) |

The first run shows a short legal notice that you must accept. Your choice is saved only on your computer.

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

## Legal Notice & Disclaimer

**Purpose.** tor_to_me is a personal, non-commercial project made for learning and experimenting with C++, terminal interfaces and the BitTorrent protocol. BitTorrent is a general-purpose file transfer technology with many lawful uses, such as distributing Linux distributions, open datasets and openly licensed media. This project is intended for lawful use only.

**What it does not include.** tor_to_me does not host, index, search for, link to or recommend any content, and it comes with no torrents or tracker lists. You supply every magnet link or `.torrent` file yourself.

**Your responsibility.** By using this software, you are responsible for:

- having the right to download **and** share the files you choose;
- following the copyright and other laws that apply where you live, and the rules of your network or internet provider;
- checking that the files you download are safe to open.

**No support for piracy.** The author does not encourage or condone copyright infringement. Please do not use this project to infringe copyright, and do not open issues or pull requests that ask for help with it or link to infringing content. They will be closed.

**Uploading and privacy.** Please understand these points before you start:

- While downloading, the client also **uploads** pieces of the files to other peers. In many places, sharing a file without permission is treated separately from downloading it. `--ulimit` slows uploads but does not turn them off.
- Other peers and trackers can see your **IP address**. This software does not provide anonymity.
- The client may ask your router to open a port automatically (UPnP / NAT-PMP).
- The client exits when the download completes, so it does not continue seeding afterwards.

**No warranty.** The software is provided "as is", without warranty of any kind. To the extent permitted by law, the author is not liable for any claim, damage or other liability arising from its use. See [LICENCE.md](LICENCE.md) for the full terms.

**No affiliation.** This project is not affiliated with or endorsed by BitTorrent, Inc., the libtorrent project, or the Tor Project. It does **not** use the Tor network.

*This notice is general information, not legal advice.*

### Where to find legal torrents

- [Ubuntu](https://ubuntu.com/download/alternative-downloads) and [Debian](https://www.debian.org/CD/torrent-cd/) installation images
- [Internet Archive](https://archive.org/) (check the rights information for each item)

---

## Acknowledgements

The BitTorrent protocol work is done by [libtorrent-rasterbar](https://www.libtorrent.org/) by Arvid Norberg and contributors (BSD-3-Clause). Command-line parsing uses [Boost.Program_options](https://www.boost.org/) (Boost Software License 1.0). Full licence texts are in [THIRD_PARTY_LICENSES.md](THIRD_PARTY_LICENSES.md).

---

## License

The tor_to_me source code is released under the MIT License — see [LICENCE.md](LICENCE.md).
