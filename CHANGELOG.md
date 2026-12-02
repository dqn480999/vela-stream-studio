# Changelog

## Unreleased

- Added DISTRIBUTION.md, THIRD_PARTY_NOTICES.md, CONTRIBUTING.md, and SECURITY.md
- Reworked README with scope, validation status, limitations, and distribution
  terms
- Documented the exact dependency licenses and versions used for testing
- Added a packaging and license checklist for binary distributions

## 0.3.0

- Hardware H.264 encoding: NVIDIA NVENC, AMD/Intel VAAPI, and x264 fallback
- Real encoder probing: each hardware encoder is opened with a test context
  before it is offered, so a missing or incompatible driver is detected
- Encoder selector in Settings and in the console setup menu
- First-run wizard: hardware detection, resolution preset, suggested bitrate,
  Twitch key entry, audio device selection, and final summary
- Setup wizard can be reopened from Settings > Controls
- README and engineering notes consolidated into one documentation set

## 0.2.1

- Limited x264 worker threads based on output resolution and frame rate
- Switched x264 to sliced threading and low-latency tune for both streaming and
  recording
- Reduced recording memory peak from roughly 1 GB to about 290 MB at 1080p30
- Added measured memory numbers to the README

## 0.2.0

- Pixel-art interface with custom buttons, icons, section headers, badges, and
  a new application logo
- Bundled Pixelify Sans and Press Start 2P fonts with Cyrillic coverage
- Redesigned top bar with live status, scene badge, and quick stream controls
- New settings window with categories, resolution presets, bitrate suggestions,
  and audio device selection
- Console setup mode: `vela --console`
- `--help` and `--version` flags
- Quick actions for resetting the layout and opening config, logs, and recordings
- Removed the build path from the binary

## 0.1.0

Initial release.

- Native C++20 streaming studio for X11
- Scenes with ordered sources and transforms
- Color, image, display capture, and window capture sources
- OpenGL compositor with live preview at output resolution
- Twitch RTMP/RTMPS output and custom RTMP servers
- MKV, MP4, and FLV recording
- PulseAudio/PipeWire desktop and microphone mixing
- Per-channel volume, mute, and RNNoise noise suppression
- Persistent JSON configuration and docking layout
- User-local installer, desktop entry, and application icon
- GitHub Actions builds for Ubuntu and Arch
