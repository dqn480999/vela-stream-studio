# Contributing

Vela is a small native application. Changes should stay focused, build cleanly,
and keep the dependency set small.

## Development setup

```bash
git clone https://github.com/dqn480999/vela-stream-studio.git
cd vela-stream-studio
./build.sh --run
```

For a faster iteration build:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DVELA_NATIVE=OFF -DVELA_LTO=OFF
cmake --build build --parallel "$(nproc)"
./build/vela
```

The project targets Linux and X11. Wayland capture is not implemented.

## Code conventions

- C++20.
- No comments in `.cpp` or `.hpp` files. Design notes belong in
  `ENGINEERING.md`, user documentation in `README.md`, and license or
  distribution details in the dedicated documents.
- Keep source files and names consistent with the existing structure.
- Avoid new dependencies unless they are necessary and their license is
  compatible with the project and with GPL-linked builds.
- Do not commit build output, recordings, local configuration, stream keys,
  screenshots containing personal desktop content, or logs.
- Keep user-visible text in English. Fonts already include Cyrillic glyphs.

## Testing

At minimum, test the area you change. For capture, audio, encoding, or UI work,
run the relevant parts of this list:

1. Build from a clean `build/` directory.
2. Start under X11 and confirm the window opens and audio devices are listed.
3. Add a color source and an image source; move and resize them.
4. Capture a display and a window; verify the preview.
5. Record a few seconds to MKV and run `ffprobe` on the result.
6. Start and stop streaming to a local RTMP server (MediaMTX is sufficient for
   the output path).
7. Open the first-run wizard from `Settings > Controls`.
8. Switch the encoder between Auto, x264, and any available hardware encoder.
9. Confirm the stream key does not appear in logs, errors, screenshots, or
   console output.
10. Close the application while recording and while streaming; check that the
    output file is finalized and the process exits.

Hardware encoders must be tested on a machine with a working driver. Do not mark
NVENC or VAAPI as verified based only on `avcodec_find_encoder_by_name`.

## Pull requests

- Keep one logical change per pull request.
- Explain what was tested and on which distribution, GPU, desktop, and audio
  server.
- Update `README.md`, `ENGINEERING.md`, `CHANGELOG.md`, and
  `THIRD_PARTY_NOTICES.md` when behavior, architecture, versions, or
  dependencies change.
- Do not add telemetry, analytics, hidden network requests, or automatic
  uploads.
- Do not change the license of existing files.

## Licensing of contributions

By submitting a contribution, you agree that it may be distributed under the
project's MIT License. Do not submit code or assets that you cannot license under
these terms.

If you add a dependency, document its version, license, and redistribution
obligations in `THIRD_PARTY_NOTICES.md`. If the dependency affects binary
distribution, update `DISTRIBUTION.md` as well.

## Security issues

Do not open a public issue for a vulnerability. Follow `SECURITY.md`.
