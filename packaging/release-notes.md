TorToMe is a small BitTorrent client for the terminal: paste a magnet link, pick your files, done.

## Download

| System | File |
| :--- | :--- |
| **Windows 10/11** | `TorToMe-@VERSION@-windows-x64-setup.exe` (installer) |
| Windows, no install | `TorToMe-@VERSION@-windows-x64-portable.zip` (unzip and run `tor_to_me.exe`) |
| **Ubuntu 24.04** | `TorToMe-@VERSION@-ubuntu24.04-amd64.deb` |
| Ubuntu 22.04 | `TorToMe-@VERSION@-ubuntu22.04-amd64.deb` |
| Fedora | `TorToMe-@VERSION@-fedora-x86_64.rpm` |
| **macOS and other Linux** | Use the [one-command installer](https://github.com/ShivanshRajput/TorToMe#quick-start-linux--macos) |

**Windows warning:** the app is new and not code-signed, so Windows may say "Windows protected your PC". Choose **More info**, then **Run anyway**. To check that your download is genuine, compare it with `SHA256SUMS.txt`.

## What it does

- Magnet links and `.torrent` files, with a picker for choosing files
- Resumes unfinished downloads
- Keeps seeding until you press `q`, or exits when finished with `--no-seed`
- Keeps no record of finished torrents
- Live speed, peers and limits, controlled from the keyboard

## Please note

- Only download or share files you own or have permission to share. See the [Legal Notice](https://github.com/ShivanshRajput/TorToMe#legal-notice--disclaimer).
- The app uploads while downloading, and afterwards until you stop seeding. Your IP address is visible to other peers.
- This is an early version. Please [report problems](https://github.com/ShivanshRajput/TorToMe/issues).
