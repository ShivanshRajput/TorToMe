TorToMe is a small BitTorrent client for the terminal: paste a magnet link, pick your files, done.

## New in this version

- **Live piece map:** see which parts of the torrent you have, which are arriving and which are rare. Press `v` for the peer table.
- **Much smoother screen:** updates up to 20 times a second instead of once.
- **Simpler setup:** just the link and the folder.
- **More downloads:** macOS, Debian, Ubuntu 26.04, and ARM computers such as the Raspberry Pi (64-bit).

## Download

| System | Most computers (Intel/AMD) | ARM 64-bit |
| :--- | :--- | :--- |
| **Windows 10/11** | `TorToMe-@VERSION@-windows-x64-setup.exe` | |
| Windows, no install | `TorToMe-@VERSION@-windows-x64-portable.zip` | |
| **macOS 15 or newer** | Use the [installer command](https://github.com/ShivanshRajput/TorToMe#quick-start-linux--macos) | `TorToMe-@VERSION@-macos-arm64.tar.gz` (M1 or newer) |
| **Ubuntu 26.04** | `TorToMe-@VERSION@-ubuntu26.04-amd64.deb` | `TorToMe-@VERSION@-ubuntu26.04-arm64.deb` |
| **Ubuntu 24.04** | `TorToMe-@VERSION@-ubuntu24.04-amd64.deb` | `TorToMe-@VERSION@-ubuntu24.04-arm64.deb` |
| Ubuntu 22.04 | `TorToMe-@VERSION@-ubuntu22.04-amd64.deb` | `TorToMe-@VERSION@-ubuntu22.04-arm64.deb` |
| **Debian 13** | `TorToMe-@VERSION@-debian13-amd64.deb` | `TorToMe-@VERSION@-debian13-arm64.deb` |
| **Fedora** | `TorToMe-@VERSION@-fedora-x86_64.rpm` | `TorToMe-@VERSION@-fedora-aarch64.rpm` |
| **Arch and other Linux** | Use the [installer command](https://github.com/ShivanshRajput/TorToMe#quick-start-linux--macos) or Docker | Same |

**macOS:** the app is not signed by Apple, so macOS blocks it when downloaded with a browser. In Terminal, allow it once and start it:

```bash
cd ~/Downloads
tar -xzf TorToMe-@VERSION@-macos-arm64.tar.gz
xattr -dr com.apple.quarantine TorToMe
./TorToMe/tor_to_me
```

**Windows warning:** the app is new and not code-signed, so Windows may say "Windows protected your PC". Choose **More info**, then **Run anyway**. To check that your download is genuine, compare it with `SHA256SUMS.txt`.

## What it does

- Magnet links and `.torrent` files, with a picker for choosing files
- Resumes unfinished downloads
- Keeps seeding until you press `q`, or exits when finished with `--no-seed`
- Keeps no record of finished torrents
- Live speed, piece map, peers and limits, controlled from the keyboard

## Please note

- Only download or share files you own or have permission to share. See the [Legal Notice](https://github.com/ShivanshRajput/TorToMe#legal-notice--disclaimer).
- The app uploads while downloading, and afterwards until you stop seeding. Your IP address is visible to other peers.
- This is an early version. Please [report problems](https://github.com/ShivanshRajput/TorToMe/issues).
