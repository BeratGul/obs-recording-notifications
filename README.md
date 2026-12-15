# OBS Recording Notifications

A small plugin for OBS Studio that shows on-screen notifications when you start/stop recording or save a replay, plus a persistent banner whenever recording is paused.

I made this because I kept forgetting when I paused a recording and ended up losing clips. I looked for plugins that solved my issue but couldn't find any. Decided to build it myself.

![Notification animation preview](docs/demo-semibold.gif)

## What it does

- Shows a slide-in popup on the right side of your screen for:
  - Recording started / paused / finished
  - Replay buffer started / stopped / saved
  - Stream started / ended
- Keeps a "Recording Paused" banner on screen until you unpause or stop recording (fades to semi-transparent after 1.5 seconds so it doesn't block what's behind it).
- Hidden from OBS capture, so the popups show up on your monitor but don't get recorded into your videos.
- Click-through and doesn't steal focus from games.
- Configurable under **Tools -> Recording Notifications...** (monitor, screen corner, paused opacity, and per-category toggles).

![Notification states](docs/states-semibold.png)

## Installation

Requires Windows 10 (2004+) or Windows 11, and OBS Studio 30+.

### Installer
1. Download the `.exe` installer from the [Releases](../../releases/latest) page.
2. Close OBS, run the installer, and reopen OBS.

You can uninstall it later from Windows Settings -> Apps.

### Manual / Portable
1. Download the `.zip` archive from [Releases](../../releases/latest).
2. Extract the `obs-recording-notifications` folder into `C:\ProgramData\obs-studio\plugins\`.
3. Restart OBS.

## Notes

- Works on the desktop, windowed games, and borderless fullscreen games. Older exclusive-fullscreen games won't show desktop overlays on top of them.
- Installs to `ProgramData\obs-studio\plugins`, future OBS updates won't wipe it out.

## License

GPL-2.0. See [LICENSE](LICENSE).
