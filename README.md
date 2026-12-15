<div align="center">

<img src="misc/dobar.svg" alt="Dobar Multimedia Player" width="180" />

# Dobar

**A fast, free, open-source cross-platform Music Library, Video & IPTV Player for Linux, Windows, and macOS.**

[![CI](https://github.com/Magpiny/dobar/actions/workflows/ci.yml/badge.svg)](https://github.com/Magpiny/dobar/actions/workflows/ci.yml)
[![License: GPL-3.0-or-later](https://img.shields.io/badge/License-GPL--3.0--or--later-2DE2E6.svg)](LICENSE)
[![C++23](https://img.shields.io/badge/C%2B%2B-23-D946EF.svg)](#tech-stack--acknowledgments)
[![Qt 6](https://img.shields.io/badge/UI-Qt%206-FF7B54.svg)](#tech-stack--acknowledgments)

</div>

---

## Screenshots

<div align="center">
  <img src="misc/dobar-app-iptv.png" alt="Dobar IPTV Channel Guide & Live Streaming" width="100%" />
  <br />
  <sub><strong>IPTV Channel Guide &amp; Live Streaming</strong></sub>
</div>

<br />

| Home Hub | Ambient Music & Lyrics Player | Distraction-Free Video Theater |
| :---: | :---: | :---: |
| ![Dobar Home](misc/dobar-app-home.png) | ![Dobar Audio Player](misc/dobar-app-audio.png) | ![Dobar Video Player](misc/dobar-app-video.png) |

## What Dobar Does
- **Adaptive Dual Interface:** Automatically switches to an immersive ambient **Music & Lyrics UI** (Albums, Artists, Tracks, Queue, progressive auto-scrolling Lyrics, 10-band EQ, ReplayGain, DAC output switcher) for audio, and a distraction-free **Theater Video UI** (hardware-accelerated 4K/8K video, `0.1×` speed controls, default-on subtitles, 3s auto-hiding controls) for video and IPTV.
- **IPTV & Network Streaming:** Plays live `.m3u` / `.m3u8` (HLS), `http(s)`, `rtsp://`, `rtmp://`, and `mms://` streams with resilient auto-reconnect buffering and embedded subtitle support (WebVTT / DVB / Closed Captions).
- **Lightweight & Multilingual:** Pure Qt6 + C++23 with zero KDE Frameworks bloat, drag-and-drop playback, instant SQLite FTS5 music search, foldable MiniDobar (`Ctrl+H`), and 11 live-switchable languages.

## Playing IPTV & Network Streams
1. Launch **Dobar** and click **Stream URL** on the Home Hub — or press **`Ctrl+U`** from anywhere (or open **`⋮` → Open Stream URL…**).
2. Paste any IPTV playlist, internet radio, or stream link and click **Play Stream** (or drag and drop a local `.m3u` / `.m3u8` / `.pls` / `.xspf` file directly onto the window).
3. Multi-channel IPTV playlists open a searchable, category-filterable **IPTV Channel Guide** with clickable channel thumbnails; single adaptive HLS streams automatically select the highest quality.
4. Dobar retries stalled streams up to **5 times** before reporting a classified error, and displays embedded subtitles (**On** by default) without ever letting missing subtitles block playback. Press **`V`** or click **`CC`** to toggle subtitles.

### Supported Streaming Protocols & Formats

| Category | Protocols & Formats | Status |
| :--- | :--- | :---: |
| **IPTV & Adaptive Video** | `.m3u`, `.m3u8` (HLS + multi-channel `tvg-logo` guide), `.mpd` (MPEG-DASH over `http://` / `https://`) | Supported |
| **Internet Radio** | `.pls`, `.xspf`, `.m3u`, `.aac`, `.mp3`, `.opus` (local & remote) | Supported |
| **Live & Multicast Streams** | `rtsp://`, `rtsps://`, `rtmp://`, `mms://`, `srt://`, `rtp://`, `udp://@239.x.x.x:port` | Supported |
| **Progressive HTTP(S) Media** | Direct `.mp4`, `.mkv`, `.webm`, `.mp3`, `.flac`, `.ogg` links (cloud drives / self-hosted servers) | Supported |
| **Untrusted LAN Shares** | `smb://`, `dav://`, `sftp://`, UNC `\\server\share` | Blocked by design (security) |

## Get & Install

Download prebuilt releases for **Linux** (AppImage, Arch/CachyOS `.pkg.tar.zst` & `PKGBUILD`), **Windows** (Portable `.zip`, `.exe` installer, `.msi`), and **macOS** (`.dmg`) from [GitHub Releases](https://github.com/Magpiny/dobar/releases), or build from source:

```bash
git clone https://github.com/Magpiny/dobar.git
cd dobar
cmake --preset release
cmake --build --preset release -j$(nproc)
cmake --install build-release --prefix ~/.local
```

Run from your application launcher or terminal:

```bash
dobar
```

> **Tip (Linux External Drives & Portal Integration):** Running `cmake --install build-release --prefix ~/.local` registers `org.magpiny.dobar.desktop` with your desktop portal so the native file picker displays mounted USB flash drives and external hard disks automatically.

## Stream Protocal and Format Support Status

| Stream / Format | Works Right Now? | Details |
| --- | :---: | --- |
| Progressive HTTP(S) Media (`.mp4`, `.mkv`, `.webm`, `.mp3`, `.flac`, `.ogg` direct links from cloud drives / self-hosted servers) | Yes | Allowed (`http://`, `https://`), hardware-decoded, seeks via HTTP range requests, and auto-switches to Music UI for audio or Video UI for video. |
| MPEG-DASH (`.mpd` over `http://`, `https://`) | Yes | Allowed (`http://`, `https://`) and decoded natively by FFmpeg's `dash` demuxer inside `libmpv` (including adaptive quality & subtitles). |
| Internet Radio (`.m3u`, `.m3u8`, `.pls`, `.aac`, `.mp3`, `.opus`) | Mostly Yes | Direct `.aac`/`.mp3`/`.opus` streams, `.m3u`/`.m3u8`, and local `.pls` files work and auto-morph to the Music UI. Not yet: `.xspf` XML playlists and remote `.pls` expansion (currently only `.m3u`/`.m3u8` is fetched remotely; `.pls` is parsed locally). |
| RTSP (`rtsp://`, `rtsps://`) | Yes | Allowed and supported natively (works for IP cameras / CCTV RTSP feeds). |
| `.sdp` session files | Local / HTTP only | Works if opened as a local `.sdp` file or over `http(s)://` (subject to FFmpeg's `protocol_whitelist` if it references `rtp`/`udp`). |
| `srt://` (Secure Reliable Transport) | Blocked by allowlist | `libmpv`/FFmpeg supports it (when built with `libsrt`), but `srt` is not in `ALLOWED_SCHEMES` yet. |
| `rtp://` & `udp://@239.x.x.x:port` (Multicast IPTV) | Blocked by allowlist | `libmpv`/FFmpeg supports both natively, but `rtp` and `udp` are not in `ALLOWED_SCHEMES` yet (and `udp://@239.x.x.x:port` needs the `@` multicast host handled in `validate_media_url`). |
| Network shares / NAS (`dav://`, `davs://`, `sftp://`, `smb://`) | Blocked by design | Intentionally blocked in media_url_validator.cpp to prevent credential/NTLM leaks from untrusted playlists (`smb://` / UNC shares). `dav://`/`davs://` work over `http(s)://` if passed as standard `https://` WebDAV URLs. |


## Tech Stack & Acknowledgments
- **Language & Build:** C++23, CMake, Ninja
- **UI & Framework:** [Qt 6](https://www.qt.io/) (LGPL-3.0 / GPL-3.0)
- **Media Engine:** [FFmpeg](https://ffmpeg.org/) (LGPL-2.1+ / GPL-2.0+ / GPL-3.0+) & [libmpv](https://mpv.io/) (GPL-2.0+ / LGPL-2.1+)
- **Metadata & Indexing:** [TagLib](https://taglib.org/) (LGPL-2.1 / MPL-1.1) & [SQLite](https://sqlite.org/) (Public Domain)

## License & Contact
Copyright © 2026 Wanjare Samuel · Licensed under **GNU General Public License v3.0 or later** (`GPL-3.0-or-later`).  
Website: [github.com/Magpiny/dobar](https://github.com/Magpiny/dobar) · Email: samuelwanjare@protonmail.com
