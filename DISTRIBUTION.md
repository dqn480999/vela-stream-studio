# Distribution

This document describes how Vela source and binaries may be redistributed. It is
a practical checklist, not legal advice. Copyright holders and your own legal
counsel have the final word on compliance.

## What this repository distributes

The repository contains source code and assets. It does not contain prebuilt
binaries. GitHub release archives are source snapshots.

Project source and original assets are licensed under the MIT License. See
`LICENSE`.

Third-party components keep their own licenses. See `THIRD_PARTY_NOTICES.md`.

## Source redistribution

You may redistribute the Vela source under the MIT License if you:

- keep the copyright notice and permission notice;
- include the MIT license text;
- do not add restrictions that conflict with the MIT License.

If you modify the source, state that it is a modified version and do not imply
that the original project endorses it.

## Binary redistribution

A compiled Vela binary links against SDL2, FFmpeg, X11, PulseAudio, and possibly
NVENC, VAAPI, and RNNoise. The license of the combined binary depends on the
libraries you link.

### GPL-linked builds

The Arch Linux FFmpeg package used for testing is `GPL-3.0-only`. It links
libx264 (`GPL-2.0-only`) and enables NVENC and VAAPI. If you distribute a binary
linked against that FFmpeg build, treat the combined binary as GPL-covered.

For such a binary you must:

- distribute it under the applicable GPL terms;
- provide the complete corresponding source for Vela and for the GPL-covered
  libraries, or a valid written offer to provide it;
- include the license texts and copyright notices;
- include the scripts and configuration needed to build the binary;
- not add restrictions beyond those allowed by the GPL;
- make it clear that the binary as a whole is GPL-covered, not MIT-only.

The Vela MIT source is compatible with inclusion in a GPL work. The MIT license
continues to apply to the original Vela code, and the GPL applies to the combined
binary as required by its terms.

### LGPL-only builds

Some distributions provide FFmpeg without GPL components. If you build against
an LGPL-only FFmpeg and do not link GPL x264, the LGPL terms apply to those
libraries. Typical obligations include:

- including the LGPL notices and license texts;
- allowing replacement or relinking of the LGPL libraries;
- providing the corresponding library source or a valid offer, as required by the
  LGPL version in use.

Do not assume that an LGPL-only build removes the need to comply with SDL2, X11,
PulseAudio, or other system library licenses.

### Bundling FFmpeg or other libraries

If you bundle FFmpeg, x264, SDL2, PulseAudio, or other libraries in an AppImage,
Flatpak, Snap, tarball, or container image, you are distributing those libraries.
You must:

- include their source or a valid source offer as required;
- include their license texts and notices;
- verify the exact build flags with `ffmpeg -buildconf`;
- declare the combined licensing in the package metadata and documentation;
- update the bundled libraries when security fixes are released.

Do not assume that a Flatpak runtime or an AppImage base image satisfies every
obligation automatically. Check the runtime's license and the libraries you add.

### Hardware drivers

Vela does not bundle the NVIDIA driver, NVENC SDK, CUDA runtime, libva, or GPU
drivers. NVENC and VAAPI are loaded through FFmpeg from the system.

- Do not redistribute NVIDIA proprietary components without the vendor's terms.
- Do not imply that Vela includes a hardware encoder or driver.
- Hardware encoding remains subject to the driver and FFmpeg build licenses.

### Fonts and artwork

Pixelify Sans and Press Start 2P are distributed under the SIL Open Font
License 1.1. The license files are in `third_party/fonts`.

Press Start 2P has a Reserved Font Name. If you modify or rename the font, follow
the OFL conditions. Do not redistribute the fonts under the Vela name as if they
were original project assets.

The Vela icon, pixel artwork, and screenshots are original project assets and are
covered by the project MIT license unless a file states otherwise.

## Trademarks and naming

Twitch is a trademark of Twitch Interactive, Inc. Vela is not affiliated with,
sponsored by, or endorsed by Twitch.

The MIT License does not grant trademark rights. If you redistribute a modified
version, do not imply that it is the official Vela release or that the original
maintainers endorse it.

The Vela name and logo are project identifiers. No trademark registration is
claimed. If you use the name for a modified distribution, make the relationship
clear.

## Privacy and network behavior

Vela does not include telemetry, analytics, advertising, or an update checker.

Network connections are made only when the user configures and starts an RTMP or
RTMPS output. The destination is the ingest server selected by the user. Twitch
dashboard and chat links are opened in the user's browser only when the user
presses the corresponding button.

The stream key is stored locally in `~/.config/vela/config.json` with mode `0600`.
RTMP URLs containing the key are redacted from logs and error messages. A user
with access to the account can still read the key.

If you redistribute a modified build, do not add telemetry or hidden network
requests without clear disclosure and user consent.

## Security

Report vulnerabilities through the process in `SECURITY.md`. Do not publish
exploit details before a fix is available.

Vela runs with the user's privileges and is not sandboxed. It reads X11 windows,
reads audio devices, and writes local files. Run it under the account and session
you trust.

## Packaging checklist

Before publishing a binary or package:

- [ ] Build from a clean checkout.
- [ ] Record the exact dependency versions and FFmpeg build configuration.
- [ ] Include `LICENSE`, `THIRD_PARTY_NOTICES.md`, `DISTRIBUTION.md`, and the
      font OFL files.
- [ ] Include the source or a valid written source offer for GPL/LGPL libraries.
- [ ] State whether the binary is GPL-covered or LGPL-linked.
- [ ] Do not label a GPL-linked binary as MIT-only.
- [ ] Check the NVIDIA/VAAPI driver terms if you redistribute them.
- [ ] Run the test checklist in `CONTRIBUTING.md`.
- [ ] Keep the stream key out of logs, artifacts, screenshots, and CI output.
- [ ] Include the Twitch trademark disclaimer.

## No warranty

Vela and its documentation are provided "as is", without warranty of any kind.
See `LICENSE` for the full disclaimer.

Nothing in this file is legal advice. If you distribute Vela commercially or
bundle GPL libraries, review the obligations with a qualified professional.
