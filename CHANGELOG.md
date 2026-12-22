# Changelog

All notable changes to this project are documented in this file. The format
is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and the
project follows [Semantic Versioning](https://semver.org/).

## [1.5.4] – 2026-12-22

### Added

- Webcam images fade smoothly into each other (about 0.8 s), both when an image is refreshed and when a tile
  switches to another image source. The cross-fade is on by default and can be switched off in the settings
  ("Cross-fade still images").

### Changed

- When a tile switches to another source, the previous picture stays on screen until the next one is ready.
  Tiles no longer turn black with "Loading..." while a webcam image downloads or a stream connects; this also
  applies between two local videos.
- A video tile is shown once the first picture of the stream has arrived; until then the tile shows the source
  name and "Connecting..." instead of a black area.
- `install.cmd` and `uninstall.cmd` check whether the Windows screen saver settings or the screen saver are still
  open and offer to close them first. The window of `install.cmd` closes by itself unless VLC is missing.

## [1.5.3] – 2026-12-21

First release.
