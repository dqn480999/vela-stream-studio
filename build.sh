#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILD_DIR="${ROOT}/build"
JOBS="$(nproc 2>/dev/null || echo 4)"
if [ "$(id -u)" -eq 0 ]; then
    SUDO=""
else
    SUDO="sudo"
fi

info() { printf '\033[1;36m[vela]\033[0m %s\n' "$*"; }
fail() { printf '\033[1;31m[vela]\033[0m %s\n' "$*" >&2; exit 1; }

need_pkg() {
    pkg-config --exists "$1" 2>/dev/null
}

install_arch() {
    local missing=()
    need_pkg sdl2 || missing+=(sdl2)
    need_pkg libavcodec || missing+=(ffmpeg)
    need_pkg x11 || missing+=(libx11)
    need_pkg xext || missing+=(libxext)
    need_pkg xcomposite || missing+=(libxcomposite)
    need_pkg xfixes || missing+=(libxfixes)
    need_pkg xrandr || missing+=(libxrandr)
    need_pkg libpulse || missing+=(libpulse)
    need_pkg gl || missing+=(mesa)
    command -v cmake >/dev/null || missing+=(cmake)
    command -v g++ >/dev/null || missing+=(gcc)
    command -v pkg-config >/dev/null || missing+=(pkgconf)
    if [ ${#missing[@]} -gt 0 ]; then
        info "Installing packages: ${missing[*]}"
        ${SUDO} pacman -S --needed --noconfirm "${missing[@]}"
    fi
    if ! pacman -Q rnnoise >/dev/null 2>&1; then
        info "Installing optional RNNoise"
        ${SUDO} pacman -S --needed --noconfirm rnnoise || true
    fi
}

install_debian() {
    local missing=()
    need_pkg sdl2 || missing+=(libsdl2-dev)
    need_pkg libavcodec || missing+=(libavcodec-dev libavformat-dev libavutil-dev libswscale-dev libswresample-dev)
    need_pkg x11 || missing+=(libx11-dev libxext-dev libxcomposite-dev libxfixes-dev libxrandr-dev)
    need_pkg libpulse || missing+=(libpulse-dev)
    need_pkg gl || missing+=(libgl1-mesa-dev)
    command -v cmake >/dev/null || missing+=(cmake)
    command -v g++ >/dev/null || missing+=(build-essential)
    command -v pkg-config >/dev/null || missing+=(pkg-config)
    if [ ${#missing[@]} -gt 0 ]; then
        info "Installing packages: ${missing[*]}"
        ${SUDO} apt-get update
        ${SUDO} apt-get install -y "${missing[@]}"
    fi
    if ! pkg-config --exists rnnoise 2>/dev/null && [ ! -f /usr/include/rnnoise.h ]; then
        info "Installing optional RNNoise"
        ${SUDO} apt-get install -y librnnoise-dev || true
    fi
}

install_fedora() {
    local missing=()
    need_pkg sdl2 || missing+=(SDL2-devel)
    need_pkg libavcodec || missing+=(ffmpeg-devel)
    need_pkg x11 || missing+=(libX11-devel libXext-devel libXcomposite-devel libXfixes-devel libXrandr-devel)
    need_pkg libpulse || missing+=(pulseaudio-libs-devel)
    need_pkg gl || missing+=(mesa-libGL-devel)
    command -v cmake >/dev/null || missing+=(cmake)
    command -v g++ >/dev/null || missing+=(gcc-c++)
    command -v pkg-config >/dev/null || missing+=(pkgconf-pkg-config)
    if [ ${#missing[@]} -gt 0 ]; then
        info "Installing packages: ${missing[*]}"
        ${SUDO} dnf install -y "${missing[@]}"
    fi
    ${SUDO} dnf install -y rnnoise-devel || true
}

install_deps() {
    if command -v pacman >/dev/null 2>&1; then
        install_arch
    elif command -v apt-get >/dev/null 2>&1; then
        install_debian
    elif command -v dnf >/dev/null 2>&1; then
        install_fedora
    else
        fail "Unsupported distribution. Install dependencies manually (see README.md)."
    fi
}

check_deps() {
    local missing=0
    for m in sdl2 libavcodec libavformat libavutil libswscale libswresample x11 xext xcomposite xfixes xrandr libpulse libpulse-simple gl; do
        if ! need_pkg "$m"; then
            info "Missing pkg-config module: $m"
            missing=1
        fi
    done
    return $missing
}

if ! check_deps; then
    install_deps
    check_deps || fail "Dependencies are still missing. See README.md."
fi

info "Configuring build in ${BUILD_DIR}"
cmake -S "${ROOT}" -B "${BUILD_DIR}" \
    -DCMAKE_BUILD_TYPE=Release \
    -DVELA_NATIVE=ON \
    -DVELA_LTO=ON

info "Compiling with ${JOBS} jobs"
cmake --build "${BUILD_DIR}" --parallel "${JOBS}"

info "Build complete: ${BUILD_DIR}/vela"

if [ "${1:-}" = "--run" ]; then
    exec "${BUILD_DIR}/vela"
fi
