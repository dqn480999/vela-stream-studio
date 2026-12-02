# Engineering notes

This is the engineering note for the project. It covers what exists, how it fits
together, what was tested, and where the rough edges are.

Related documents: `README.md`, `DISTRIBUTION.md`, `THIRD_PARTY_NOTICES.md`,
`CONTRIBUTING.md`, `SECURITY.md`.

## State

- C++20, Linux, X11
- SDL2, OpenGL 3.3, Dear ImGui 1.93.1 (docking branch)
- FFmpeg for H.264/AAC and muxing
- PulseAudio / PipeWire for audio
- RNNoise optional
- MIT for the project, third-party licenses listed in the README
- Version 0.3.0

Vela is not an OBS fork. It is a small app with one window and a limited set of
sources. The code is intentionally comment-free. Design notes live here.

The main development machine is an Arch-based EndeavourOS box with an NVIDIA
GTX 970, X11, PipeWire, one analog output, and one analog input.

## What was tested

- Build with GCC 16.2.1 and CMake 4.5.1
- Screen capture and window capture, including a window covered by another
  window
- Compositor preview, fit/stretch scaling, selection outline
- Desktop and microphone capture, RNNoise, mute and volume
- Recording: 10.3 s MKV, H.264 High/yuv420p/bt709, 1920x1080 at 30 fps, AAC LC
  48 kHz stereo, valid duration and trailer
- RTMP: streamed to a local MediaMTX server. MediaMTX saw H264 and MPEG-4 Audio;
  `ffprobe` on the live RTMP URL reported 1920x1080 at 30 fps and AAC 48 kHz
  stereo.
- UI: scenes, sources, properties, audio mixer, Go Live, settings, toasts,
  docking, clean exit via the window manager and SIGTERM
- Pixel UI, custom buttons, icons, badges, fonts, new logo, settings categories
- Console mode: banner, menu, video/encoder/stream/audio/recording/scene
  screens, diagnostics, and launching the GUI
- Idle CPU around 36% of one core at 1080p30 with display capture
- Memory at 1080p30: about 145 MB RSS idle (110 MB PSS), about 290 MB peak while
  recording, about 165 MB after stopping, about 29 MB in console mode
- Hardware encoder detection: NVENC and VAAPI are opened with a small probe before
  they are offered. On this machine both probes fail (NVIDIA driver API mismatch
  and no VAAPI driver), so the automatic choice falls back to x264.
- First-run wizard: encoder detection, resolution presets, suggested bitrate,
  Twitch key, audio devices, and final summary

Not tested:

- A real Twitch ingest with a live key. The RTMP path itself is verified, but
  the owner still needs to confirm the actual Twitch endpoint.
- Wayland capture
- Multi-hour sessions and audio drift
- Other distributions outside the CI container builds

## Build

```bash
./build.sh --run
```

`build.sh` checks for the development packages, installs what is missing with
`pacman`, `apt-get`, or `dnf`, then configures CMake with LTO and native CPU
flags. For faster local iterations:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DVELA_NATIVE=OFF -DVELA_LTO=OFF
cmake --build build --parallel "$(nproc)"
```

Runtime files:

- `~/.config/vela/config.json`
- `~/.config/vela/imgui.ini`
- `~/.local/state/vela/vela.log`
- `~/Videos/Vela`

## How a frame gets to the screen

`Application::run` does the following each frame:

1. Poll SDL events and pass them to ImGui.
2. Skip rendering while the window is minimized.
3. Make sure the active scene exists and sync the runtime sources.
4. Let each source upload a new capture frame to its OpenGL texture.
5. Render the scene into an FBO at output resolution.
6. If streaming or recording, read the FBO back at the output frame rate and
   push the RGBA buffer into the active output sessions.
7. Draw the ImGui interface into the window and swap buffers.
8. Save settings every couple of seconds if they changed.

Sources are stored in `SceneData`. `SceneRuntime` only owns the runtime objects
and is keyed by source id. `sync()` runs every frame, but each source compares
its settings and only restarts capture when something relevant changed.

### Threads

| Thread | Work |
| --- | --- |
| main | SDL, ImGui, OpenGL, compositor, config |
| one per capture source | XShm or XComposite capture, pixel conversion, frame publish |
| desktop audio | `pa_simple_read`, gain, mute, ring buffer |
| microphone | `pa_simple_read`, RNNoise, gain, mute, ring buffer |
| mixer | pull 480 frames every 10 ms, sum, levels, push to sinks |
| output session | drain audio, encode video and audio, write packets, flush |

All OpenGL calls stay on the main thread. Capture threads never touch GL.
`FrameMailbox` uses a sequence number so the render thread only uploads a frame
when it is actually new.

### Coordinates and flips

- Scene coordinates are pixels with y growing downward.
- The projection maps canvas pixels to output pixels.
- Capture textures keep row 0 at the top, so quads use `v = 0` at the top.
- `glReadPixels` returns rows bottom-up. `Compositor::readback` flips them before
  FFmpeg sees the buffer.
- The preview passes `uv0 = (0, 1), uv1 = (1, 0)` to `ImGui::Image` to invert
  the FBO again.
- Rotation is done on the CPU by rotating four corners. There is no per-source
  model matrix.

## Code map

```
src/main.cpp                 argument parsing, XInitThreads, GUI or console
src/cli/ConsoleApp.*         terminal setup menu
src/core/Application.*       window, GL context, loop, scene/output orchestration
src/core/Config.*            config structs, defaults, JSON read/write
src/core/Log.*               logger, file permissions
src/core/Paths.*             XDG paths and recording folder
src/render/GL.*              minimal GL 3.3 loader
src/render/Renderer.*        textures, shader, framebuffer, quad drawing
src/render/Compositor.*      scene rendering and readback
src/capture/X11Capture.*     display and window capture threads
src/capture/X11Info.*        monitor and window enumeration
src/scene/Sources.*          color, image, display, window sources
src/scene/SceneRuntime.*     runtime source lifetime
src/audio/PulseDevices.*     sink/source enumeration
src/audio/Denoiser.*         RNNoise wrapper
src/audio/AudioEngine.*      capture threads, mixer, levels, sinks
src/encode/Encoders.*        NVENC/VAAPI/x264 probing and fallback order
src/encode/OutputSession.*   encoder, muxer, writer thread, VAAPI upload path
src/stream/Twitch.*          ingest list, URL building, dashboard/chat
src/stream/StreamController.* stream and recording sessions
src/ui/UI.*                  ImGui windows and actions
src/ui/PixelUI.*             pixel theme, fonts, buttons, icons, badges, logo
src/ui/FileBrowser.*         in-app file and folder picker
third_party/fonts/           Pixelify Sans and Press Start 2P (SIL OFL)
```

## Capture notes

- Display capture tries XShm and falls back to `XGetImage`.
- Window capture redirects the window with XComposite and asks for its pixmap
  every frame.
- XComposite images on this system had `red_mask`, `green_mask`, and `blue_mask`
  set to zero. The converter falls back to the normal 0x00RRGGBB layout in that
  case. Without that fallback the capture is black.
- XImage data is BGRX on little-endian. The converter writes RGBA and sets alpha
  to 255.
- Display capture overlays the cursor with `XFixesGetCursorImage`.
- XShm cleanup needs to detach, clear the image data pointer before
  `XDestroyImage`, then `shmdt` and `shmctl`. The code also removes a segment
  that was created but never attached.
- `XSetErrorHandler` ignores async X errors. A closed window would otherwise
  kill the process.
- `XInitThreads()` runs in `main` before anything else.
- Window ids stay valid only while the window exists. There is no automatic
  reattach by title.
- The SDL window uses WM_CLASS `vela`, and the window list filters that class so
  the app does not offer itself as a source.

## Audio notes

- Capture uses `PA_SAMPLE_FLOAT32LE` at 48 kHz.
- Desktop requests stereo, the microphone requests mono. Mono is duplicated to
  stereo.
- Empty device names resolve to the default source or the default sink monitor.
- `AudioEngine::configure` only restarts a channel when its device changed;
  volume, mute, and denoise are updated live.
- The mixer pulls exactly 480 stereo frames every 10 ms. Underruns are filled
  with silence.
- RNNoise gets 480-sample blocks scaled to int16 range, then the result is
  scaled back to floats.
- Output sessions are `AudioSink`s. The mixer calls them while holding the sink
  mutex, so removing a sink in `stop()` cannot race with a callback.
- Audio is discarded until the first video frame is encoded. Then the ring is
  cleared and audio PTS starts at zero. Without this, audio starts before video.

Known weakness: the microphone and desktop capture clocks are independent. There
is no adaptive resampling, so long sessions can drift.

## Encoding notes

- `OutputSession` opens an FLV context for RTMP and lets FFmpeg infer the format
  from the extension for files.
- Video uses an H.264 encoder selected by id: `x264`, `nvenc`, or `vaapi`. The
  id is resolved through `encoderFallbacks()` before a session starts. `auto`
  tries available hardware first and always ends at x264.
- Encoder probing opens each hardware encoder with a 1280x720 test context, so a
  driver mismatch is caught before it reaches the stream. The probe result is
  cached until the user presses Detect again.
- x264 uses YUV420P, BT.709, global header, sliced threading, and a low-latency
  tune for recording as well as streaming. The thread count is 4 for 1080p30 and
  below, 6 for moderate rates, and 8 for 1080p60 and 1440p.
- NVENC uses YUV420P input, `preset=medium`, `tune=ll`, CBR, zero latency, and no
  B-frames.
- VAAPI creates an `AVHWDeviceContext` and `AVHWFramesContext` with NV12 software
  frames. `encodeVideo` scales RGBA to NV12, uploads with
  `av_hwframe_transfer_data`, and sends the VAAPI frame. The hardware frame is
  allocated per encoder call and freed after `avcodec_send_frame`.
- The recording memory peak is about 290 MB at 1080p30 with x264. Hardware
  encoders use less system RAM but depend on the driver and FFmpeg build.
- Audio is AAC, FLTP, 48 kHz stereo, 1024-sample frames.
- Video time base is `1/fps`; audio is `1/sampleRate`. Packets are rescaled to
  the stream time base before writing.
- Packets go through `av_interleaved_write_frame`. That function takes ownership
  and zeroes the packet size, so the code saves `packetSize` first for stats.
- Stop flushes both encoders with a null frame, then calls `av_write_trailer`.
  Do this before freeing the format context.
- A write error stops the worker and clears `active_`. The application loop
  notices the dead session, records the error, and calls `stop()` to join and
  clean up.
- The full output URL is never logged. `safeUrl()` keeps the base and replaces
  the last path segment with `***`. FFmpeg messages go through a callback that
  redacts RTMP URLs as well.
- The config and log files are created with mode 0600.

## UI notes

- The interface is pixel-art by design. `PixelUI.cpp` has the palette, material
  style, custom button drawing, pixel icon masks, badges, toggles, segmented
  level meters, and the logo tile.
- Fonts are Pixelify Sans (body, small, heading, display) and Press Start 2P
  (wordmark). Both have Cyrillic glyphs. They live in `third_party/fonts` and
  are installed to `share/vela/fonts`. At runtime the loader checks
  `VELA_FONT_DIR`, the executable directory, `third_party/fonts`, the current
  directory, and the system share paths. Do not remove the fallback to the
  default ImGui font.
- The docking layout is built once when `imgui.ini` does not exist. The top bar
  adds 64 px above the dock space, so the bottom audio panel needs a slightly
  larger split than before.
- Panel names are `Scenes`, `Sources`, `Preview`, `Properties`, and
  `Audio Mixer`.
- `ImTextureID` is `ImU64` in this ImGui version. Cast texture ids directly.
- Custom buttons use `FindRenderedTextEnd`, so `BROWSE###image` shows `BROWSE`
  and keeps a stable id. Use the `###` suffix when the same visible label would
  appear more than once in a window.
- Avoid full-width labelled ImGui controls. Labels are drawn to the right and
  get clipped in the narrow docks. Put the label above and use a `##` id, or
  reserve space for the label.
- The file picker is part of the app. There is no GTK or portal dependency.
- The window icon is generated as a 16x16 pixel grid in `Application.cpp`.
  `data/vela.svg` uses the same design.
- The first-run wizard is `drawSetupWizard`. It opens while
  `setupCompleted == false`. `ConfigStore::load` treats a missing field as true
  so old configs do not see the wizard again. The wizard can be reopened from
  Settings > Controls.
- The wizard applies `encoder.codec = "auto"` and a suggested bitrate on a new
  install only. A rerun keeps the user's current values.

## Console mode

`vela --console`, `-c`, or `--tui` runs `ConsoleApp`. It does not create a window,
a GL context, or an audio engine. It loads the same JSON config, shows an ANSI
banner and a numbered menu, and saves changes directly.

Screens: video presets/custom, encoder presets and bitrate, stream ingest/key,
audio device selection, recording folder and format, scenes, diagnostics. Option
1 saves the config and returns `ConsoleResult::LaunchGui`, then `main` starts the
normal application. The key input uses `termios` to disable echo. Diagnostics use
`listMonitors()` and `queryAudioDevices()`, so they can take a couple of seconds.

If you add a config field, update `ConsoleApp` as well as the GUI and
`ConfigStore`.

## Config

`AppConfig` contains:

- `video`: canvas size, output size, fps
- `encoder`: codec id (`auto`, `x264`, `nvenc`, `vaapi`), x264 preset, video
  bitrate, keyframe interval, audio bitrate
- `stream`: ingest id, custom ingest URL, stream key, channel name
- `record`: folder and format
- `audio`: desktop and microphone device names, volumes, mutes, denoise
- `scenes`: scene id, name, background, sources
- `activeSceneId`, `setupCompleted`

Source fields:

- `id`, `name`, `type`
- `transform`: x, y, width, height, rotation, opacity, visible, flips
- `settings`: image path and mode, packed RGBA color, monitor index, window id
  and title, cursor flag, capture fps

Colors are packed as `0xRRGGBBAA`. Empty audio device names mean system default.
An empty ingest id means automatic Twitch.

## Extending it

### New source type

1. Add the enum value in `core/Config.hpp`.
2. Map it to a name in `Config.cpp` and add defaults in `makeSource`.
3. Add JSON fields if needed and update both serializers.
4. Implement `ISource` in `scene/Sources.cpp` and update the factory.
5. Add menu entries in `UI::drawMenuBar`, `UI::drawSources`, and the Add Source
   popup.
6. Add a properties branch in `UI::drawProperties`.
7. Update the README and this file.

### New encoder

1. Add a selection to `EncoderSettings`.
2. Extend `OutputSession::openVideo` to pick the encoder and set its pixel
   format and options.
3. Make the scaler target the encoder's pixel format.
4. Add the UI option.
5. Test both a file and RTMP output.

### New hotkey

Shortcuts are checked in `UI::frame` with `ImGui::IsKeyPressed`. Keep the
`WantTextInput` guard so typing does not trigger actions. Global X11 grabs are
not implemented.

## Known limitations

- No Wayland capture
- No scene transitions, media, browser, text, or filter sources
- Window capture does not reattach after the window is recreated
- Audio drift is not corrected
- Readback is synchronous; a PBO path would lower CPU use
- Streaming and recording encode twice
- No replay buffer or multi-track recording
- No OAuth. The Twitch stream key is pasted from the dashboard
- No translation layer

## Test checklist

1. Build from a clean `build/` directory.
2. Start under X11 and confirm both audio channels open.
3. Add color, image, display, and window sources. Move and resize them.
4. Record 10 seconds and check the file with `ffprobe`.
5. Stream to MediaMTX and run `ffprobe` on the live URL.
6. Confirm the stream key does not appear in the log.
7. Confirm `config.json` is mode 0600.
8. Restart and check that scenes, layout, and devices persist.
9. Exit while streaming and confirm the trailer is written.

Local RTMP test:

```bash
mkdir -p /tmp/mediamtx && cd /tmp/mediamtx
curl -sSL -o m.tar.gz \
  https://github.com/bluenviron/mediamtx/releases/latest/download/mediamtx_v1.21.4_linux_amd64.tar.gz
tar xzf m.tar.gz
./mediamtx
```

Set the ingest to `rtmp://127.0.0.1:1935/live`, use a key such as
`live_1234567890_abcdef`, go live, then run:

```bash
ffprobe -v error \
  -show_entries stream=codec_name,codec_type,width,height,r_frame_rate,sample_rate,channels \
  rtmp://127.0.0.1:1935/live/live_1234567890_abcdef
```

## Release notes

- The repository is public at `https://github.com/dqn480999/vela-stream-studio`.
- Current release tag is `v0.3.0`.
- Do not commit `build/`, recordings, local configs, or logs.
- `.gitignore` covers the usual artifacts. `.gitattributes` marks the vendored
  Dear ImGui tree so GitHub does not count it as first-party code.
- The screenshot and demo art in `docs/` are synthetic. Do not replace them with
  screenshots that show personal desktop content or stream keys.
- Keep source comments out. If something needs an explanation, write it here or
  in the README.
- Keep dependencies to what is already used unless there is a clear reason to
  add more. The build script and CMake are meant to stay simple.

## Notes for the next person

The weakest parts are audio clock drift and synchronous readback. Hardware
encoding is implemented but only the x264 path has been exercised on this
machine; NVENC and VAAPI still need testing on working drivers. Wayland capture
would need a different pipeline (PipeWire screencast or the xdg-desktop-portal),
not a small patch.

The most fragile piece is window capture. Test it after any XComposite change
and on a system with a compositing window manager. The mask-zero fallback is
there for a reason.

Real Twitch output still needs a test with a live key. The RTMP code path is
fine, but the owner should do that before calling the release done.
