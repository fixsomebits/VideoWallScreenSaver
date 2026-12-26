# FixSomeBits VideoWallScreenSaver

VideoWallScreenSaver is a Windows screen saver that turns your screen into a video wall: **local videos**, **public webcams** (holiday
destinations, mountains, cities, space) and the **RTSP streams of your own surveillance cameras** – in one tile or as a
grid of up to 16 tiles or with one large and several small tiles, on one or all monitors.

## Features

- **Webcam images** (JPEG/PNG) that are reloaded at an interval – work **without VLC**
- **Video streams** (HLS `.m3u8`, HTTP, MJPEG) and **RTSP cameras** (user/password, RTSP over TCP)
- **Local videos**: a folder (optionally with subfolders) or a single file; random or sequential order,
  optional random start position, adjustable maximum length per video
- **107 built-in, checked sources**, grouped by region (Siegerland & Sauerland, Germany, Alps, Northern Europe,
  North America, volcanoes, Asia, South America, Antarctica, space & earth) and theme – see [docs/CAMERAS.md](docs/CAMERAS.md)
- 11 layouts: automatic, 1 tile, 2 side by side, 2 × 2, 3 × 3, 4 × 4, one large tile with 3, 4, 5 or 7 small
  tiles around it, two large tiles with 3 small ones – all monitors or primary monitor only
- Rotation with staggered switching and smooth cross-fades between webcam images; captions with name, image
  time stamp, LIVE indicator and optional clock
- Unreachable sources are skipped and retried later (30 s, 60 s … up to 5 min); dropped streams reconnect
- Settings dialog in German and English (automatic by system language) with a **preview** for every source
- Credentials are stored **encrypted with Windows DPAPI** (per Windows user)
- 64-bit Windows (the source code can also be built as 32-bit version)

![Settings dialog](docs/screenshot_settings.png)

## Requirements

- Windows 10 or 11 (Windows 7/8.1 should work but are not tested)
- For video streams, RTSP cameras and local videos: **[VLC media player 3.x](https://www.videolan.org/vlc/)**,
  **64-bit version** (the 64-bit screen saver cannot load a 32-bit VLC). VLC is **not** included.
  Webcam images work without VLC.

The screen saver looks for VLC in this order:

1. the folder set in *Settings → VLC folder*
2. the registry entries of the VLC installer (`HKLM`/`HKCU\SOFTWARE\VideoLAN\VLC`)
3. `%ProgramFiles%\VideoLAN\VLC`, `%ProgramFiles(x86)%\VideoLAN\VLC`, `%LOCALAPPDATA%\Programs\VideoLAN\VLC`
4. a `VLC` subfolder next to the `.scr` file (portable VLC)

If only a 32-bit VLC is found, the settings dialog says so and asks for the 64-bit version of VLC.

## Installation

1. Download `VideoWallScreenSaver-<version>.zip` from the releases and unpack it.
2. Run **`install.cmd`**. It asks for administrator rights, copies `VideoWallScreenSaver.scr` to
   `C:\Windows\System32`, makes it the active screen saver for the current user and opens the Windows screen saver
   settings. It also tells you if the 64-bit VLC is missing.
3. Click **Settings…** there to choose sources and the layout.

If the Windows screen saver settings or VideoWallScreenSaver are still open, `install.cmd` and
`uninstall.cmd` offer to close them first. Otherwise the file is in use and the open window would show
the old version.

Manual installation: copy `VideoWallScreenSaver.scr` to `C:\Windows\System32` and select
**VideoWallScreenSaver** in *Settings → Personalization → Lock screen → Screen saver*.
In the Windows list the screen saver is called **VideoWallScreenSaver**.
The context menu entry **Install** of the `.scr` file does not copy the file; it only uses it from where it is.

A double click on the `.scr` file starts the screen saver as a test (that is how Windows opens `.scr` files);
move the mouse or press a key to end it. The settings open with a right click → **Configure** or with `/c`.

### Uninstallation

Run **`uninstall.cmd`**. It deactivates the screen saver (only if it is the active one), removes it from
`C:\Windows\System32` (administrator rights) and asks whether the settings and custom sources in
`%APPDATA%\VideoWallScreenSaver` should be deleted as well.

## Sources

| Type | Address / path | VLC |
|---|---|---|
| Webcam image | direct image URL, e.g. `https://service.hilchenbach.de/Marktplatz.jpg` | no |
| Video stream | direct stream URL, e.g. `https://…/playlist.m3u8`, `http://…/video.mjpg` | yes |
| RTSP camera | e.g. `rtsp://192.168.1.64:554/Streaming/Channels/102` | yes |
| Local videos | folder or file, e.g. `D:\Videos\Aquarium` | yes |

Hikvision: channel `101` is the main stream, `102` the sub stream. For tiles the sub stream is usually the better
choice (less load, less bandwidth). Enter user and password in the fields of the source, not in the URL
(URLs with embedded credentials are stored encrypted as well).

Built-in sources cannot be edited or removed, only enabled or disabled. *Edit…* offers to create an editable copy.

### Notes

- **Connection limit of cameras:** many IP cameras only allow a few simultaneous streams. Every PC that shows a camera
  in the screen saver uses one of them. If the limit is reached, the camera is shown as unreachable – use the sub
  stream, an NVR or an RTSP proxy (e.g. MediaMTX).
- **Privacy:** surveillance cameras are visible on the unattended screen while the screen saver runs.
- **Public webcams** belong to their operators. The built-in list is meant for private use; please respect the
  operators' terms of use. Webcam portals that use a player page with short-lived stream links (feratel, panomax,
  livespotting, earthcam, …) and YouTube streams cannot be used.
- Captions are drawn below the picture; nothing is drawn on top of a running video.
- While Windows has switched the display off (power plan), streams, videos and image downloads are paused.
- When a tile switches, the previous picture stays until the next one is ready, so tiles do not go black while a
  webcam image loads or a stream connects. Still images are cross-faded; videos and streams cannot be faded and
  switch directly.

## Settings

| Setting | Description |
|---|---|
| Layout | automatic (2 × 2 from 4 sources per monitor, otherwise 1 tile), 1 tile, 2 side by side, 2 × 2, 3 × 3, 4 × 4, 1 large + 3 small (right), 1 large + 4 small (below), 1 large + 5 small (right and below), 1 large + 7 small (right and below), 2 large + 3 small (below); the dialog shows a sketch. The large tile is the first tile (audio, if enabled) |
| Monitors | all monitors or primary monitor only |
| Switch after | seconds until a tile shows the next source (only if there are more sources than tiles) |
| Order | random or sequential |
| Captions / clock | caption bar with name, time stamp of the image, LIVE indicator, optional clock |
| Cross-fade still images | on (default): a new webcam image fades in smoothly over the previous one (about 0.8 s), both when an image is refreshed and when the tile switches to another image source; off: the new image replaces the old one at once |
| Audio | muted, or audio of the first video tile |
| Max. length of local videos | 0 = play completely |
| Random start position | local videos longer than one minute start at a random position |
| Network buffer | VLC network caching in ms (default 1000) |
| Language | automatic, German, English |
| Log file | writes `VideoWallScreenSaver.log` |

Settings and custom sources are stored in `%APPDATA%\VideoWallScreenSaver\settings.ini`.

## Command line

| Argument | Function |
|---|---|
| `/s` | start the screen saver |
| `/c` or no argument | settings dialog |
| `/p <hwnd>` | preview in the Windows screen saver settings |
| `/w` | test mode in a window (ESC closes) |

## Building

MinGW-w64 (Linux cross compiler or MSYS2):

```sh
make            # build/x64/VideoWallScreenSaver.scr
make x86        # optional 32-bit build (build/x86, not released)
```

The camera list is generated from `tools/catalog.py` (writes `src/catalog.inc` and `docs/CAMERAS.md`).

The release ZIP contains `VideoWallScreenSaver.scr`, the scripts `dist/install.cmd` and `dist/uninstall.cmd`,
the documentation and the license files.

## Disclaimer / Haftungsausschluss

**Disclaimer:** This software is provided free of charge as a private, non-commercial project, WITHOUT ANY WARRANTY.
Use it at your own risk. Liability is limited to intent and gross negligence as far as the law allows; mandatory
statutory liability remains unaffected.

**Haftungsausschluss:** Diese Software wird unentgeltlich als privates, nicht-kommerzielles Projekt bereitgestellt.
Es wird keine Gewähr für Fehlerfreiheit, Eignung für einen bestimmten Zweck oder ununterbrochenen Betrieb übernommen;
die Nutzung erfolgt auf eigenes Risiko. Der Autor haftet nur für Vorsatz und grobe Fahrlässigkeit (§§ 521, 523, 524 BGB).
Zwingende gesetzliche Haftung bleibt unberührt. Ergänzend gelten die Abschnitte 15–17 der GNU GPL v3.

## License

GPL-3.0-or-later with additional terms according to section 7(b) (attribution) and 7(c) (marking of modified
versions) – see [LICENSE](LICENSE) and [NOTICE](NOTICE).

VLC media player is not included; it is installed separately by the user (VideoLAN, LGPL-2.1-or-later).
Builds made with MinGW-w64/GCC contain parts of the compiler runtime libraries
(GCC Runtime Library Exception; mingw-w64 runtime, see
[`licenses/COPYING.MinGW-w64-runtime.txt`](licenses/COPYING.MinGW-w64-runtime.txt)).

© 2026 Markus Debus – fixsomebits is a private, non-commercial hobby project.
Website: [www.fixsomebits.net](https://www.fixsomebits.net) – Contact: info@fixsomebits.net
