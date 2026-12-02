# Third-party notices

Vela Stream Studio includes or links against third-party software. This file
lists the components, the versions used for testing, and their licenses.

The project source is licensed under the MIT License (see `LICENSE`). This file
does not change the terms of any third-party license.

## Bundled components

| Component | Version | License | Location |
| --- | --- | --- | --- |
| Dear ImGui | 1.93.1 (docking branch) | MIT | `third_party/imgui` |
| nlohmann/json | 3.11.3 | MIT | `third_party/nlohmann/json.hpp` |
| stb_image | 2.34 | MIT or public domain | `third_party/stb/stb_image.h` |
| Pixelify Sans | current upstream | SIL OFL 1.1 | `third_party/fonts/PixelifySans.ttf` |
| Press Start 2P | current upstream | SIL OFL 1.1, Reserved Font Name "Press Start 2P" | `third_party/fonts/PressStart2P.ttf` |

Copyright notices:

- Dear ImGui: Copyright (c) 2014-2026 Omar Cornut.
- nlohmann/json: Copyright (c) 2013-2023 Niels Lohmann.
- stb_image: Copyright (c) 2017 Sean Barrett.
- Pixelify Sans: Copyright 2021 The Pixelify Sans Project Authors.
- Press Start 2P: Copyright 2012 The Press Start 2P Project Authors.

The full MIT text appears at the end of this file. The Dear ImGui license is also
included at `third_party/imgui/LICENSE.txt`. The font licenses are included at
`third_party/fonts/OFL-PixelifySans.txt` and
`third_party/fonts/OFL-PressStart2P.txt`.

The bundled font files are unmodified. Press Start 2P has a Reserved Font Name;
redistributors must not rename or modify that font without following the OFL
conditions.

## System libraries

These libraries are linked at runtime but are not vendored in this repository.
The versions below are from the Arch Linux test system. Other distributions will
provide different versions and may use different build options.

| Component | Version tested | License | Notes |
| --- | --- | --- | --- |
| SDL2 (`sdl2-compat`) | 2.32.74 | Zlib | Window, input, OpenGL context |
| FFmpeg | 9.1 | GPL-3.0-only on Arch | H.264/AAC encoding and muxing |
| x264 | 0.165 | GPL-2.0-only | Software H.264 encoder |
| libpulse | 17.0 | LGPL-2.1-or-later | Audio capture |
| libX11 / Xext / Xcomposite / Xfixes / Xrandr | 1.8.x / 1.3.x / 0.4.x / 6.x / 1.5.x | MIT / X11 | X11 capture and window enumeration |
| RNNoise | 0.2 | BSD-3-Clause | Optional microphone suppression |
| Mesa / OpenGL driver | 26.3.1 | MIT AND BSD-3-Clause AND SGI-B-2.0 | System GPU driver |
| libva | system package | MIT | VAAPI support when available |
| NVIDIA driver / NVENC SDK | system package | Proprietary NVIDIA terms | Not distributed by Vela |

The Arch FFmpeg package used for testing reports `GPL-3.0-only` and is built with
`--enable-gpl --enable-version3 --enable-libx264 --enable-nvenc --enable-vapoursynth`
and without an observed `--enable-nonfree` flag. Check the build configuration of
the FFmpeg package you distribute against:

```bash
ffmpeg -buildconf
```

If you distribute a binary linked against a GPL FFmpeg build and libx264, the
combined binary is subject to GPL obligations. See `DISTRIBUTION.md`.

## Not bundled

Vela does not include or redistribute:

- the NVIDIA driver, NVENC SDK, or CUDA runtime;
- libva or GPU drivers;
- FFmpeg, x264, PulseAudio, SDL2, or X11 libraries;
- Twitch branding, artwork, or account data.

Users install these through their distribution or hardware vendor.

## MIT License text

Copyright (c) 2026 Vela contributors

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.

The same MIT terms apply to Dear ImGui, nlohmann/json, and the MIT alternative
for stb_image, with the copyright holders listed above.

## SIL Open Font License

Pixelify Sans and Press Start 2P are distributed under the SIL Open Font License
1.1. The full license texts and copyright lines are in the `third_party/fonts`
directory. The fonts are bundled unmodified.

## Reporting license issues

If you believe a license or notice is missing, open an issue in the repository
with the component name and the file involved. Do not assume that the project's
MIT license applies to a third-party component.
