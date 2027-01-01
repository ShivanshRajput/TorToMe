<p align="center">
  <img src="assets/logo.png" alt="TorToMe logo" width="200">
</p>

# tor_to_me — Terminal BitTorrent Client

![License](https://img.shields.io/badge/license-MIT-green) ![C++17](https://img.shields.io/badge/C%2B%2B-17-blue)

> A lightweight, interactive terminal BitTorrent client built with C++17 and `libtorrent-rasterbar`.

> [!WARNING]
> **Only download or share files that you own, or that you have permission to download and share** (for example Linux ISOs, public-domain works, or openly licensed media).
> BitTorrent **uploads to other people while you download, and afterwards until you stop seeding**, and your **IP address is visible** to them.
> Please read the [Legal Notice & Disclaimer](#legal-notice--disclaimer) before using this software.

---

## Quick start (Linux & macOS)

**1. Install.** Paste this into a terminal:

```bash
curl -fsSL https://raw.githubusercontent.com/ShivanshRajput/TorToMe/main/install.sh | sh
```

**2. Run.** Use the command the installer prints at the end, usually:

```bash
tor_to_me
```

**3. Try it with a legal torrent.** When asked, paste this link to [*Big Buck Bunny*](https://peach.blender.org/about/), a free, openly licensed film by the Blender Foundation (about 264 MB). Press Enter at the other questions to accept the defaults.

```text
magnet:?xt=urn:btih:dd8255ecdc7ca55fb0bbf81323d87062db1f6d1c&dn=Big+Buck+Bunny&tr=udp%3A%2F%2Fexplodie.org%3A6969&tr=udp%3A%2F%2Ftracker.coppersurfer.tk%3A6969&tr=udp%3A%2F%2Ftracker.empire-js.us%3A1337&tr=udp%3A%2F%2Ftracker.leechers-paradise.org%3A6969&tr=udp%3A%2F%2Ftracker.opentrackr.org%3A1337&tr=wss%3A%2F%2Ftracker.btorrent.xyz&tr=wss%3A%2F%2Ftracker.fastcast.nz&tr=wss%3A%2F%2Ftracker.openwebtorrent.com&ws=https%3A%2F%2Fwebtorrent.io%2Ftorrents%2F&xs=https%3A%2F%2Fwebtorrent.io%2Ftorrents%2Fbig-buck-bunny.torrent
```

<details>
<summary><b>What does the installer do?</b></summary>

[`install.sh`](install.sh) installs the needed build tools and libraries if they are missing (it may ask for your password), builds the app, and copies it to `~/.local`. On Linux it also adds TorToMe to your app menu. It works on Ubuntu, Debian, Fedora, Arch and similar systems, and on macOS with [Homebrew](https://brew.sh). You can read the script before running it.

To remove the app later, see [Uninstall](#uninstall).

</details>

Prefer a ready-made package? The [latest release](https://github.com/ShivanshRajput/TorToMe/releases/latest) has downloads for Ubuntu, Debian, Fedora (Intel/AMD and ARM) and Macs with Apple Silicon.

Prefer Docker or building it yourself? See [Other ways to install](#other-ways-to-install).

## Windows

**1. Download** the file ending in `windows-x64-setup.exe` from the [latest release](https://github.com/ShivanshRajput/TorToMe/releases/latest).

**2. Run it.** The app is new and not code-signed, so Windows may say "Windows protected your PC". Choose **More info**, then **Run anyway**.

**3. Open TorToMe** from the Start menu and paste the sample link above to try it.

Prefer not to install anything? Download the `portable.zip`, unzip it and run `tor_to_me.exe`.

---

## Features

- **Interactive terminal wizard** — run `tor_to_me` with no flags to paste a magnet link or drag-and-drop a `.torrent` file and pick your download folder (auto-detects your OS `Downloads` folder). Download and upload speeds default to **unlimited**.
- **Live piece map** — a grid of green blocks shows which parts of the torrent you have, which are arriving, and which are missing, updated up to 20 times a second. Light pink means only one connected peer has that part; dark pink means none do. Press `v` to see the peer table instead.
- **Magnet links & `.torrent` files** — supports both via the interactive prompt or `--url`.
- **Selective multi-file picker** — interactive checkbox TUI for multi-file torrents (`↑`/`↓` or `j`/`k`, `Space`, `a`, `n`, `Enter`, `q`).
- **Resume & auto-cleanup** — saves fast-resume state outside your `Downloads` folder across restarts (`q` / `Ctrl+C`), automatically starts fresh if you delete the partial files, and cleans up `.fastresume` / `.parts` temp files once a download completes.
- **Seeding you control** — when a download finishes, the app keeps sharing it and says so clearly, with the amount uploaded, ratio and time. Press `q` to stop, or use `--no-seed` to exit as soon as the download finishes.
- **No download history** — nothing about a finished torrent is kept. See [Privacy](#privacy).
- **Real status & ETA** — shows state (`Fetching metadata`, `Checking files`, `Downloading`, `Seeding`, `Paused`), smoothed ETA, seeders/peers, active speed limit, and a persistent recent-events log.
- **Post-metadata disk-space check** — verifies remaining selected bytes against free disk space and pauses with a warning if space is low.
- **Live terminal controls** — `p` pause/resume, `v` switch between the piece map and peers, `s` sort peers, `+`/`-` adjust download limit (±2 Mbps), `0` unlimited, `q` or `Ctrl+C` safe exit.
- **Desktop notifications** — notifies on completion via `notify-send` (Linux) or `osascript` (macOS).
- **Speed tuning** — parallel downloading via libtorrent with DHT, LSD, UPnP, NAT-PMP, scaled `aio_threads`, and raised connection/request queue limits.

---

## Usage

### Interactive mode (recommended)
```bash
tor_to_me
```
1. Paste a `magnet:?...` link or drag-and-drop a `.torrent` file.
2. Press Enter to use your detected `Downloads` folder (or paste a custom path).
3. For multi-file torrents, use the checkbox UI to pick which files to download.

### CLI flags (non-interactive / overrides)
```bash
tor_to_me --url "magnet:?xt=urn:btih:..." --path ~/Downloads --dlimit 2048 --ulimit 256
```

| Flag | Description |
| :--- | :--- |
| `-h`, `--help` | Show help |
| `--version` | Show the version |
| `-u`, `--url <SOURCE>` | Magnet link or path to a `.torrent` file |
| `-p`, `--path <DIR>` | Download folder (defaults to `Downloads`) |
| `--dlimit <kB/s>` | Override download limit in kB/s (`0` = unlimited) |
| `--ulimit <kB/s>` | Override upload limit in kB/s (`0` = unlimited) |
| `-v`, `--verbose` | Start with the peer table instead of the piece map |
| `--no-peers` | Start with the piece map (default) |
| `--no-seed` | Exit when the download finishes instead of seeding (automatic when not run in a terminal) |
| `--accept-notice` | Accept the legal notice without prompting (for scripts) |

The first run shows a short legal notice that you must accept. Your choice is saved only on your computer.

### Live keyboard controls

| Key | Action |
| :--- | :--- |
| `p` | Pause / Resume |
| `v` | Switch between the piece map and the peer table |
| `s` | In the peer table: cycle the sort order (`Down↓`, `Progress%`, `Up↑`) |
| `+` / `-` | Adjust the download limit, or the upload limit while seeding (`±2 Mbps`) |
| `0` | Reset that limit to unlimited |
| `q` or `Ctrl+C` | While downloading: save progress and exit. While seeding: stop seeding and exit |

---

## Privacy

- **No history.** The app keeps no list of the torrents you download. The moment a download finishes, its resume file is deleted, before seeding starts.
- **Unfinished downloads** need a small resume file, which includes the torrent's name, so they can continue later. It is deleted when the download finishes. To forget unfinished downloads too, delete the folder below.
- **Notifications** say only that a download is complete, without its name, because your system may keep a notification history.
- **No analytics or accounts.** The app does not report anything to the author.

This covers what the app itself stores. The downloaded files stay on your computer, a command you type with `--url` may be saved in your terminal's history, and other peers and trackers can see your IP address while you download or seed.

| OS | Resume files for unfinished downloads |
| :--- | :--- |
| Linux | `~/.local/state/tor_to_me/resume/` |
| macOS | `~/Library/Caches/tor_to_me/resume/` |
| Windows | `%LOCALAPPDATA%\tor_to_me\resume\` |

---

## Other ways to install

### Docker

```bash
git clone https://github.com/ShivanshRajput/TorToMe.git
cd TorToMe
docker build -t tor_to_me .
docker run --rm -it --user "$(id -u):$(id -g)" \
  -v "$HOME/Downloads:/downloads" -v tor_to_me_data:/data tor_to_me
```

Keep the default folder (`/downloads`) when asked. It is your real `Downloads` folder; files saved anywhere else are deleted with the container.

### Build it yourself

First install the tools and libraries for your system:

#### Debian / Ubuntu
```bash
sudo apt update
sudo apt install -y build-essential cmake pkg-config \
  libboost-program-options-dev libtorrent-rasterbar-dev
```

#### Fedora
```bash
sudo dnf install -y gcc-c++ cmake pkgconf boost-devel rb_libtorrent-devel
```

#### Arch Linux
```bash
sudo pacman -Syu base-devel cmake boost libtorrent-rasterbar
```

#### macOS (Homebrew)
```bash
brew install cmake pkg-config boost libtorrent-rasterbar
```

Then get the code and build it:

```bash
git clone https://github.com/ShivanshRajput/TorToMe.git
cd TorToMe
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

The compiled binary is `./build/tor_to_me`.

To install system-wide:
```bash
sudo cmake --install build
```

---

## Uninstall

Close the app first. **Your downloaded files are never removed.**

### Linux & macOS

```bash
curl -fsSL https://raw.githubusercontent.com/ShivanshRajput/TorToMe/main/uninstall.sh | sh
```

[`uninstall.sh`](uninstall.sh) works whether you used the install command, a `.deb` or `.rpm` package, or `sudo cmake --install`. It may ask for your password. It removes the app and its saved data, which is the progress of unfinished downloads and your accepted notice. The libraries stay installed, because other apps may use them.

| To | Put this before `sh` at the end of the command |
| :--- | :--- |
| Keep your saved data, for example to reinstall later | `KEEP_DATA=1` |
| Uninstall from a folder you chose with `PREFIX` | `PREFIX=/that/folder` |

If you use the macOS download (`.tar.gz`), also delete its `TorToMe` folder.

### Windows

Open **Settings → Apps → Installed apps**, find **TorToMe** and choose **Uninstall**. This removes the saved data too.

For the portable version, delete its folder and `%LOCALAPPDATA%\tor_to_me`.

### Docker

```bash
docker rmi tor_to_me
docker volume rm tor_to_me_data
```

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
- After a download finishes, the client **keeps uploading (seeding)** until you press `q` or close it. Use `--no-seed` to turn this off.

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
