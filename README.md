# Vela Stream Studio

Vela is a native Linux app for streaming to Twitch. It handles scenes, screen
and window capture, audio mixing, recording, and RTMP output without a browser
or Electron runtime. The interface uses a pixel-art style with bundled fonts
and hand-drawn pixel icons.

![Vela Stream Studio](docs/screenshot.png)

It is deliberately small: one window, a few source types, and the settings most
streams actually use. The compositor runs on OpenGL, capture and audio run on
their own threads, and the encoder writes through FFmpeg.

## What it does

- Scenes with color, image, display capture, and window capture sources
- Move, resize, rotate, flip, and fade sources
- Twitch over RTMP or RTMPS, or any custom RTMP server
- Record to MKV, MP4, or FLV
- Desktop and microphone audio with volume, mute, and RNNoise suppression
- Hardware H.264 encoding through NVIDIA NVENC or AMD/Intel VAAPI
- Automatic encoder detection with x264 fallback
- First-run setup that detects hardware, suggests a bitrate, and connects Twitch
- Saved scenes, audio devices, encoder settings, and window layout
- Settings presets for 720p, 1080p, and 1440p, plus suggested bitrates
- Terminal setup mode with `vela --console`
- `F9` to go live, `F10` to record

## Requirements

- Linux with an X11 session. Wayland capture is not supported yet.
- OpenGL 3.3
- SDL2
- FFmpeg with libx264 and AAC
- Xlib, Xext, XComposite, XFixes, XRandR
- PulseAudio or PipeWire with `pipewire-pulse`
- RNNoise is optional and only disables microphone suppression if missing
- Hardware encoding is optional. NVIDIA needs a working NVENC driver and an
  FFmpeg build with `h264_nvenc`. AMD/Intel need a working VAAPI driver and
  `h264_vaapi`. Vela tests the encoder at startup and falls back to x264.

Vela forces the SDL X11 backend, so it will not start without `DISPLAY`.

## Build and run

```bash
git clone https://github.com/dqn480999/vela-stream-studio.git
cd vela-stream-studio
./build.sh --run
```

`build.sh` installs missing development packages with `pacman`, `apt-get`, or
`dnf`, then builds with LTO and `-march=native`.

To install the binary, icon, and desktop entry into `~/.local`:

```bash
./install.sh
```

Manual build:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DVELA_NATIVE=ON
cmake --build build --parallel "$(nproc)"
./build/vela
```

Command line options:

```bash
vela --console   # terminal setup menu
vela --help
vela --version
```

## Console mode

`vela --console` opens a terminal menu with an ASCII logo. It can change video,
encoder (including hardware detection), stream, audio, recording, and scene
settings without starting the GUI.
Everything is saved to the same configuration file, and option 1 starts the
graphical interface afterwards.

```text
  ██╗   ██╗███████╗██╗      █████╗
  ██║   ██║██╔════╝██║     ██╔══██╗
  ██║   ██║█████╗  ██║     ███████║
  ╚██╗ ██╔╝██╔══╝  ██║     ██╔══██║
   ╚████╔╝ ███████╗███████╗██║  ██║
    ╚═══╝  ╚══════╝╚══════╝╚═╝  ╚═╝

  [1] Start GUI            [5] Audio devices
  [2] Video                [6] Recording
  [3] Encoder              [7] Scenes
  [4] Stream / Twitch      [8] Diagnostics
                           [9] Save and exit
```

## First run

On a new configuration Vela opens a setup wizard before the main window. It
detects NVENC/VAAPI, picks `auto` or x264, suggests a bitrate for the selected
resolution, offers Twitch key entry, and lets you choose audio devices. You can
skip it and run it later from `Settings > Controls`.

![First run setup](docs/setup.png)

## Streaming to Twitch

1. Use the setup wizard, or open `Tools > Settings > Stream`.
2. Click `Open Twitch Dashboard`.
3. Copy the primary stream key from the dashboard.
4. Paste it into Vela and close the settings window.
5. Click `Go Live` or press `F9`.

The key is stored in `~/.config/vela/config.json` with mode `0600`. It is
masked in the UI, the log, and FFmpeg error messages.

For another RTMP service, select `Custom RTMP / RTMPS server`, enter the base
URL (for example `rtmp://192.168.1.10:1935/live`), and paste the key as usual.
Vela appends the key to that URL.

A channel name is optional. It is only used by `Stream > Open Twitch Chat`.

## Using it

**Settings.** Open `Tools > Settings` or the gear button. The window has
categories for video, audio, encoder, stream, recording, controls, and about.
Video has resolution presets. Encoder has a codec selector (Auto, NVENC, VAAPI,
x264), a Detect button, a suggested bitrate, and battery/balanced/quality
shortcuts. Controls has a layout reset, the setup wizard, and shortcuts to the
config folder, log, and recordings.

**Scenes.** `+ New Scene` adds an empty scene. The list on the left switches
between them.

**Sources.** `+ Add Source` adds a color, image, display capture, or window
capture. Sources are drawn from bottom to top; the list shows the top one
first. Right-click a source to rename, duplicate, reorder, or delete it.

**Transform.** Select a source and edit position, size, rotation, opacity, or
flips in the Properties panel. `Fit to canvas` and `Center` are shortcuts for
common placements.

**Display capture** records the whole monitor, including the Vela window. Use
window capture when you want to show a specific application.

**Window capture** stores the X11 window id. If the window is closed or
recreated, pick it again from the list.

**Audio.** The mixer has two channels: Desktop Audio captures the monitor of
the selected output device, and Microphone captures the selected input. Both
have volume and mute. The microphone also has RNNoise suppression when the
library was available at build time.

**Recording.** Recordings go to the configured folder and use a timestamp in
the filename. MKV is the default because it remains readable if the app or
system crashes. MP4 and FLV are also available.

Streaming and recording can run together. They use separate encoders, so expect
roughly double the encoding cost.

## Keyboard shortcuts

| Key | Action |
| --- | --- |
| `F9` | Start or stop streaming |
| `F10` | Start or stop recording |
| `Ctrl+S` | Save settings |

## Files

| Path | Contents |
| --- | --- |
| `~/.config/vela/config.json` | Scenes, audio, encoder, stream, and recording settings |
| `~/.config/vela/imgui.ini` | Docked window layout |
| `~/.local/state/vela/vela.log` | Application log |
| `~/Videos/Vela` | Default recording folder |

The config and log files are created with owner-only permissions.

## Resource use

Measured on the development machine with a 1920x1080 display capture at 30 FPS:

| Mode | Memory |
| --- | --- |
| GUI idle | about 145 MB RSS (110 MB PSS) |
| Recording at 1080p30 | about 290 MB peak |
| After recording stops | about 165 MB |
| Console mode | about 29 MB |

The numbers include the SDL, FFmpeg, X11, and NVIDIA driver libraries and were
measured with x264. A 1080p60 session uses more memory because the encoder
buffers more frames. Hardware encoding offloads the CPU but still needs the
GPU driver and FFmpeg support; Vela falls back to x264 when a hardware encoder
cannot be opened.

## Known limitations

- X11 only. Display and window capture do not work on native Wayland.
- No scene transitions, media sources, browser sources, text sources, or filters.
- Window capture is tied to the X11 window id and does not reattach by title.
- Desktop and microphone clocks are not resampled, so very long sessions can
  drift.
- Streaming while recording encodes the video twice.
- Twitch uses a pasted stream key. There is no OAuth flow.

## Troubleshooting

**"No X11 display found"**

Start Vela inside an X11 session. On Wayland, log into an X11 session first.

**The preview is black for display capture**

Display capture sees the whole monitor, including Vela itself. This is normal
on X11. Use window capture or minimize Vela while testing.

**Window capture is black**

Make sure the window still exists. If it was restarted, add it again from the
window list.

**No audio**

Open the audio mixer, press `Refresh devices`, and choose the devices
explicitly. Check that PipeWire or PulseAudio is running.

**"RNNoise missing"**

Install `rnnoise` on Arch or `librnnoise-dev` on Debian/Ubuntu and rebuild.

## Project layout

```
src/core      application loop, config, logging, paths
src/render    OpenGL loader, textures, shaders, framebuffer, compositor
src/capture   X11 screen and window capture, monitor and window lists
src/scene     source implementations and runtime scene sync
src/audio     PulseAudio devices, capture threads, mixer, RNNoise
src/encode    FFmpeg H.264/AAC output session
src/stream    Twitch URLs and stream/record controller
src/cli       terminal setup menu
src/ui        Dear ImGui pixel interface, theme, widgets, file browser
third_party   Dear ImGui, nlohmann/json, stb_image, pixel fonts
data          desktop entry and icon
docs          screenshot and demo art
```

[ENGINEERING.md](ENGINEERING.md) has the architecture notes, threading details,
test results, and extension guide.

## License

MIT for the project. Third-party components keep their own licenses:

- Dear ImGui: MIT
- nlohmann/json: MIT
- stb_image: public domain / MIT
- Pixelify Sans: SIL Open Font License 1.1
- Press Start 2P: SIL Open Font License 1.1
- SDL2: zlib
- FFmpeg, x264, PulseAudio, RNNoise: their respective licenses

If you distribute a compiled binary, check the licenses of the system FFmpeg
build you link against. A build with libx264 is GPL.

## Status

0.3.0 works for local recording and Twitch streaming on X11. It has been built
and tested on Arch and is covered by a basic Ubuntu/Arch CI build. Real Twitch
output still needs a test with a live key. See `ENGINEERING.md` for the rest.
