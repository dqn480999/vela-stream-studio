# Security

## Supported versions

Security fixes are applied to the current release line. At the time of writing
that is 0.3.x. Older releases may not receive fixes.

## Reporting a vulnerability

Use GitHub's private vulnerability reporting for this repository if it is
available:

https://github.com/dqn480999/vela-stream-studio/security/advisories/new

If private reporting is not available, contact the maintainer through the GitHub
profile before publishing details. Include:

- affected version or commit;
- distribution, desktop, and session type;
- reproduction steps;
- impact and any known workaround.

Do not open a public issue with exploit details before a fix or mitigation is
available.

## Security model

Vela is a native desktop application running with the privileges of the user who
starts it. It is not a sandbox.

It can:

- read the X11 display and capture windows;
- read audio input and monitor sources;
- write recordings and configuration files;
- open a network connection to the configured RTMP or RTMPS server;
- open dashboard and chat URLs in the default browser when the user requests it.

It does not include a privileged service, a setuid helper, telemetry, analytics,
or an auto-updater.

## Stream key handling

The stream key is stored in `~/.config/vela/config.json` with mode `0600`. Vela
masks it in the interface and redacts RTMP URLs from its log and FFmpeg log
messages.

Limitations:

- A user or process with access to the account can read the key.
- A process with access to the application's memory can read the key.
- Screenshots or screen recordings of the settings window can expose the key if
  `Show key` is enabled.
- Log redaction is not a substitute for protecting the account.

Use a dedicated stream key and rotate it in the Twitch dashboard if it is
exposed.

## Local files

Vela reads images selected by the user, X11 windows, and audio devices. It writes
configuration, logs, and recordings. Paths are taken from the configuration and
the file picker.

The application does not run downloaded code, plugins, scripts, or browser
content.

## Third-party dependencies

Vela relies on system libraries and drivers. Vulnerabilities in FFmpeg, SDL2,
X11, PulseAudio, RNNoise, the OpenGL driver, or the GPU driver are outside the
project's control. Keep the system updated and use distribution security
advisories.

The FFmpeg configuration affects the license of distributed binaries. See
`DISTRIBUTION.md` and `THIRD_PARTY_NOTICES.md`.

## Reporting non-security bugs

Use the public issue tracker for crashes, capture problems, audio problems,
encoding errors, and packaging questions. Remove stream keys, tokens, personal
paths, and personal desktop content from logs and screenshots before posting.
