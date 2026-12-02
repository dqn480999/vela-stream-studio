# Vela Stream Studio

Vela is a native Linux streaming application for Twitch and other RTMP services.
It is written in C++20 and targets X11. The application provides scenes, display
and window capture, audio mixing, H.264 encoding, local recording, and RTMP
output without a browser or Electron runtime.

![Vela Stream Studio](docs/screenshot.png)

Vela is an independent implementation and is not a fork of OBS Studio. It is
designed around a small dependency set: SDL2, OpenGL, FFmpeg, PulseAudio or
PipeWire, and optional RNNoise.

## Scope

Vela covers a focused part of a streaming workflow:

- scene composition;
- display and window capture on X11;
- desktop and microphone mixing;
- H.264 and AAC encoding;
- Twitch or custom RTMP output;
- local recording.

It is not a full OBS replacement. Transitions, browser and media sources, text
sources, filters, plugin support, multiple audio tracks, and native Wayland
capture are not implemented.

## Features

- Scenes with color, image, display capture, and window capture sources
- Move, resize, rotate, flip, and fade sources
- Twitch over RTMP or RTMPS, or a custom RTMP server
- Recording to MKV, MP4, or FLV
- Desktop and microphone audio with volume, mute, and RNNoise suppression
- H.264 encoding with x264, NVIDIA NVENC, or AMD/Intel VAAPI
- Encoder probing with automatic fallback to x264
- First-run setup for encoder detection, bitrate, Twitch, and audio
- Saved scenes, audio devices, encoder settings, and window layout
- Resolution and bitrate presets
- Terminal setup mode with `vela --console`
- `F9` to go live, `F10` to record

## Requirements

- Linux with an X11 session. Vela forces the SDL X11 backend and will not start
  without `DISPLAY`.
- OpenGL 3.3.
- SDL2.
- FFmpeg with H.264 and AAC encoding support.
- Xlib, Xext, XComposite, XFixes, and XRandR.
- PulseAudio or PipeWire with `pipewire-pulse`.
- RNNoise is optional. Without it, the noise suppression control is disabled.

Hardware encoding is optional:

- NVIDIA requires a working NVENC driver and an FFmpeg build with `h264_nvenc`.
- AMD and Intel require a working VAAPI driver and an FFmpeg build with
  `h264_vaapi`.
- Vela probes the encoder at runtime. If the encoder cannot be opened, it falls
  back to x264.

## Build and run

```bash
git clone https://github.com/dqn480999/vela-stream-studio.git
cd vela-stream-studio
./build.sh --run
```

`build.sh` checks for missing development packages, installs them with `pacman`,
`apt-get`, or `dnf`, then builds with LTO and `-march=native`.

Install the binary, icon, desktop entry, and fonts into `~/.local`:

```bash
./install.sh
```

Manual build:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DVELA_NATIVE=ON
cmake --build build --parallel "$(nproc)"
./build/vela
```

Command-line options:

```bash
vela --console   # terminal setup menu
vela --help
vela --version
```

## First run

On a new configuration Vela opens a setup wizard before the main window. It
probes the available encoders, offers a resolution and bitrate, accepts a Twitch
stream key, and lets you choose audio devices. The wizard can be skipped and
reopened from `Settings > Controls`.

![First run setup](docs/setup.png)

## Streaming to Twitch

1. Use the setup wizard, or open `Tools > Settings > Stream`.
2. Open the Twitch dashboard from the settings window.
3. Copy the primary stream key.
4. Paste it into Vela.
5. Click `Go Live` or press `F9`.

The stream key is stored in `~/.config/vela/config.json` with mode `0600`. Vela
masks the key in the interface and redacts RTMP URLs containing it from its log
and FFmpeg messages.

For another RTMP service, choose `Custom RTMP / RTMPS server`, enter the base URL
(for example `rtmp://192.168.1.10:1935/live`), and paste the key. Vela appends
the key to the URL.

A channel name is optional and is only used by `Stream > Open Twitch Chat`.

Vela does not implement Twitch OAuth. Streaming requires a stream key copied from
the Twitch dashboard.

## Using Vela

**Scenes.** `New Scene` creates an empty scene. The scene list switches between
compositions.

**Sources.** `Add Source` adds a color, image, display capture, or window capture.
Sources are drawn from bottom to top. Right-click a source to rename, duplicate,
reorder, or delete it.

**Transform.** Select a source and edit position, size, rotation, opacity, or
flips in the Properties panel. `Fit to canvas` and `Center` are quick placement
actions.

**Display capture** captures the whole monitor, including the Vela window. Use
window capture when you need to show one application.

**Window capture** stores the X11 window id. If the target window is closed or
recreated, select it again from the window list.

**Audio.** The mixer has two channels. Desktop Audio captures the monitor of the
selected output device. Microphone captures the selected input. Both have volume
and mute. The microphone has RNNoise suppression when RNNoise was available at
build time.

**Encoder.** Settings > Encoder offers `Auto`, available hardware encoders, and
x264. `Detect` reruns the hardware probe. `Auto` tries available hardware first
and always keeps x264 as a fallback.

**Recording.** Recordings use a timestamped filename. MKV is the default because
it remains readable if the application or system stops unexpectedly. MP4 and FLV
are also available.

Streaming and recording can run together. They use separate encoder sessions, so
the encoding cost is roughly doubled.

## Console mode

`vela --console` opens a terminal menu with an ASCII logo. It can edit video,
encoder, stream, audio, recording, and scene settings without starting the GUI.
It uses the same configuration file. Option 1 starts the graphical interface.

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

The configuration and log files are created with owner-only permissions.

## Resource use

Measured on the development machine with 1920x1080 display capture at 30 FPS and
the x264 encoder:

| Mode | Memory |
| --- | --- |
| GUI idle | about 145 MB RSS (110 MB PSS) |
| Recording at 1080p30 | about 290 MB peak |
| After recording stops | about 165 MB |
| Console mode | about 29 MB |

The numbers include SDL, FFmpeg, X11, and NVIDIA driver libraries. A 1080p60
session uses more memory because the encoder buffers more frames. Hardware
encoding can reduce CPU load, but memory use depends on the driver and the
encoder implementation.

## Validation

Tested at runtime:

- Arch-based EndeavourOS, X11, NVIDIA GTX 970, PipeWire
- Display capture and window capture, including a covered window
- Compositor, transforms, scene switching, and the pixel interface
- Desktop and microphone capture, RNNoise, mute, and volume
- x264 recording at 1920x1080 and 30 FPS, validated with `ffprobe`
- RTMP output to a local MediaMTX server, validated with `ffprobe`
- Console mode and the first-run wizard
- Encoder probes and x264 fallback when hardware encoders are unavailable

Not verified:

- A real Twitch ingest with a live stream key. The RTMP path was tested against
  MediaMTX, not against Twitch.
- Actual NVENC or VAAPI encoding on a working hardware driver. The development
  machine had a driver/FFmpeg mismatch for NVENC and no usable VAAPI driver, so
  only the probe and fallback paths were exercised there.
- Runtime behaviour on Ubuntu, Fedora, or other distributions. CI only builds
  them.
- Wayland, multi-monitor mixed-DPI setups, and multi-hour sessions.

CI builds on Ubuntu 24.04 and an Arch container. CI does not run a GUI, GPU,
audio, or capture tests.

## Known limitations

- X11 only. Display and window capture do not work on native Wayland.
- No scene transitions, media sources, browser sources, text sources, or filters.
- No plugin system.
- Window capture is tied to the X11 window id and does not reattach by title.
- Desktop and microphone clocks are not resampled, so very long sessions can
  drift.
- Streaming while recording encodes the video twice.
- Twitch uses a pasted stream key. There is no OAuth flow.
- No automatic reconnect after a network failure.
- No update checker, telemetry, or crash reporter. MKV recordings are the
  recommended recovery format.

## Troubleshooting

**No X11 display found**

Start Vela inside an X11 session. On Wayland, log into an X11 session first.

**Black preview for display capture**

Display capture sees the whole monitor, including Vela itself. This is expected
on X11. Use window capture or minimize Vela while testing.

**Window capture is black**

Make sure the window still exists. If it was restarted, select it again from the
window list.

**No audio**

Open the audio mixer, press `Refresh devices`, and choose the devices explicitly.
Check that PipeWire or PulseAudio is running.

**RNNoise missing**

Install `rnnoise` on Arch or `librnnoise-dev` on Debian/Ubuntu and rebuild.

**Hardware encoder is not listed**

Check the GPU driver and the FFmpeg build. NVENC needs a recent NVIDIA driver and
an FFmpeg build with `h264_nvenc`. VAAPI needs a working libva driver and an
FFmpeg build with `h264_vaapi`. Use `Settings > Encoder > Detect` after updating
the driver.

## Project layout

```
src/core      application loop, config, logging, paths
src/render    OpenGL loader, textures, shaders, framebuffer, compositor
src/capture   X11 screen and window capture, monitor and window lists
src/scene     source implementations and runtime scene sync
src/audio     PulseAudio devices, capture threads, mixer, RNNoise
src/encode    encoder probing, FFmpeg output session
src/stream    Twitch URLs and stream/record controller
src/cli       terminal setup menu
src/ui        Dear ImGui pixel interface, theme, widgets, file browser
third_party   Dear ImGui, nlohmann/json, stb_image, pixel fonts
data          desktop entry and icon
docs          screenshots and demo artwork
```

## Documentation

- [ENGINEERING.md](ENGINEERING.md) — architecture, threading, capture and encoding
  notes, test checklist, extension guide.
- [DISTRIBUTION.md](DISTRIBUTION.md) — source and binary distribution terms,
  GPL/LGPL obligations, packaging checklist.
- [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) — dependency versions,
  licenses, and copyright notices.
- [CONTRIBUTING.md](CONTRIBUTING.md) — build, test, and contribution rules.
- [SECURITY.md](SECURITY.md) — vulnerability reporting and security model.
- [CHANGELOG.md](CHANGELOG.md) — release history.

## Distribution and licensing

The project source is licensed under the MIT License. See [LICENSE](LICENSE).

The source repository does not ship prebuilt binaries. GitHub release archives are
source snapshots.

A compiled binary is a combined work with the libraries it links. In particular:

- The Arch Linux FFmpeg package used for testing is `GPL-3.0-only` and links
  libx264 (`GPL-2.0-only`). A binary linked against that FFmpeg build must be
  distributed under GPL terms, with the complete corresponding source and
  notices. It cannot be presented as MIT-only.
- Other distributions may provide an LGPL-only FFmpeg build, which changes the
  obligations for the linked libraries. Check `ffmpeg -buildconf` and the
  installed package licenses.
- NVENC and VAAPI are system driver/FFmpeg features. Vela does not bundle the
  NVIDIA driver, the NVIDIA encoding SDK, or libva.

Do not redistribute the bundled fonts under the project name. Pixelify Sans and
Press Start 2P are licensed under the SIL Open Font License 1.1. Press Start 2P
has a Reserved Font Name; do not modify or rename it.

Twitch is a trademark of Twitch Interactive, Inc. Vela is not affiliated with or
endorsed by Twitch.

See [DISTRIBUTION.md](DISTRIBUTION.md) for the full checklist and
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) for license texts and notices.
This documentation is not legal advice.

## Status

Version 0.3.0 is a functional development release. It is suitable for local
recording and RTMP testing on X11. Real Twitch output and hardware encoding still
need verification on the target drivers. See the validation section and
[ENGINEERING.md](ENGINEERING.md) for details.
