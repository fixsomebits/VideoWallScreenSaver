# Changelog

All notable changes to this project are documented in this file. The format
is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and the
project follows [Semantic Versioning](https://semver.org/).

## [1.5.5] – 2026-12-26

### Added

- While the display is switched off by the power plan, all streams, videos and image downloads are paused;
  they resume when the display comes back on.
- A hint in the source dialog when stored credentials cannot be decrypted (e.g. settings copied from another
  user or PC).

### Fixed

- The display now switches off after the time set in the Windows power plan while the screen saver is running.
  The screen saver window blocked the request to switch the display off.
- If VLC could not be started with the usual options, the fallback no longer lets VLC keep the display on.
- A stream that has nothing to rotate to is kept running instead of reconnecting at every switch.
- Image downloads that are no longer needed are skipped instead of piling up when the network hangs.
- Stopping players no longer waits for one slow stream (several stop threads).
- Moving the mouse ends the screen saver even if the mouse hook is not available.
- Passwords are no longer trimmed; credentials that cannot be decrypted are kept instead of being overwritten
  when the settings are saved.
- URLs with user name and password are stored encrypted and masked in the list and the log for all source
  types, not only for RTSP.
- Install/uninstall script: only screen savers and settings windows of the current Windows session are
  closed; the scripts also work from folders whose name contains an apostrophe.
- Smaller robustness fixes (video window creation, resizing during a transition, limit for the number of
  custom sources in the settings file).

## [1.5.4] – 2026-12-22

First release.
