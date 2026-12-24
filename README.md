# OBS Recording Notifications

A small plugin for OBS Studio that shows on-screen notifications when you start/stop recording or save a replay, plus a persistent banner whenever recording is paused.

I made this because I kept forgetting when I paused a recording and ended up losing clips. I looked for plugins that solved my issue but couldn't find any. Decided to build it myself.

![Notification animation preview](docs/preview.gif)

## What it does

- Shows a slide-in popup on your screen for:
  - Recording started / paused / finished
  - Replay buffer started / stopped / saved
  - Stream started / ended
- Warns you with a red "Recording Failed" popup if OBS stops recording because of an error, such as a full disk. This one always shows for 4 seconds, even if "Recording Saved" is turned off.
- Keeps a "Recording Paused" banner on screen until you unpause or stop recording (fades to semi-transparent after 1.5 seconds, and can optionally minimize to just the pause icon so it doesn't block what's behind it).
- Shows one notification at a time: the previous one closes and the next opens in the same spot. If something else happens while paused, the paused banner comes back afterwards.
- Shows compact corner status icons while recording, paused, streaming, or running the replay buffer (can be repositioned or turned off in settings).
- Hidden from OBS capture, so the popups show up on your monitor but don't get recorded into your videos.
- Click-through and doesn't steal focus from games.

![Notification states](docs/states.png)

![Corner status indicators](docs/status-indicators.png)

## Settings

Open **Tools -> Recording Notifications...** in OBS to customize how notifications behave:

![Settings dialog](docs/settings-dialog.png)

- **Display:** Pick which monitor to show popups on, choose any of the 4 screen corners, and adjust how long notifications stay on screen.
- **Paused Banner:** Choose whether "Recording Paused" stays on screen until you resume, optionally minimize it to just the pause icon on standby, and adjust its standby opacity (defaults to 50%).
- **Notifications:** Individually toggle any of the 8 notification events on or off.
- **Replay Buffer:** Optional **Instant Replay Fix** that restarts the replay buffer right after saving to clear old buffered footage and prevent overlapping clips.
- **Status Indicator:** Show compact corner icons while recording, paused, streaming, or running the replay buffer, with configurable corner position and opacity.
- Use **Test** to preview your monitor and corner without starting a recording, and **Test Paused** to preview the paused banner and its standby look.

## Installation

Requires Windows 10 (2004+) or Windows 11, and 64-bit OBS Studio 30.2+.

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
- Installs to `ProgramData\obs-studio\plugins`

## License

GPL-2.0. See [LICENSE](LICENSE).

The bundled Inter font is licensed separately under the SIL Open Font License 1.1. See [assets/Inter-LICENSE.txt](assets/Inter-LICENSE.txt).
