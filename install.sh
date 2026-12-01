#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PREFIX="${PREFIX:-$HOME/.local}"

"${ROOT}/build.sh"

install -Dm755 "${ROOT}/build/vela" "${PREFIX}/bin/vela"
install -Dm644 "${ROOT}/data/vela.svg" "${PREFIX}/share/icons/hicolor/scalable/apps/vela.svg"
install -Dm644 "${ROOT}/data/vela.desktop" "${PREFIX}/share/applications/vela.desktop"
install -d "${PREFIX}/share/vela/fonts"
install -m644 "${ROOT}/third_party/fonts/PixelifySans.ttf" "${PREFIX}/share/vela/fonts/PixelifySans.ttf"
install -m644 "${ROOT}/third_party/fonts/PressStart2P.ttf" "${PREFIX}/share/vela/fonts/PressStart2P.ttf"
install -m644 "${ROOT}/third_party/fonts/OFL-PixelifySans.txt" "${PREFIX}/share/vela/fonts/OFL-PixelifySans.txt"
install -m644 "${ROOT}/third_party/fonts/OFL-PressStart2P.txt" "${PREFIX}/share/vela/fonts/OFL-PressStart2P.txt"

if command -v update-desktop-database >/dev/null 2>&1; then
    update-desktop-database "${PREFIX}/share/applications" >/dev/null 2>&1 || true
fi

if command -v gtk-update-icon-cache >/dev/null 2>&1; then
    gtk-update-icon-cache -q "${PREFIX}/share/icons/hicolor" >/dev/null 2>&1 || true
fi

printf '\033[1;36m[vela]\033[0m Installed to %s/bin/vela\n' "${PREFIX}"
printf '\033[1;36m[vela]\033[0m Launch it from your application menu or run: vela\n'
