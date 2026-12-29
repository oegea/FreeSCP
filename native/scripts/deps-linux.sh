#!/usr/bin/env bash
# Everything needed to build, test and package FreeSCP on Ubuntu 22.04 / Debian 12 or newer.
# Usage: native/scripts/deps-linux.sh [more packages ...]
#
# DEB_CACHE=<dir>: the downloaded packages are kept there and installed from there the next time, without
# asking the package servers (CI: they are sometimes very slow). Anything missing there is downloaded as usual.
set -euo pipefail
SUDO=(); [ "$(id -u)" = 0 ] || SUDO=(sudo)
root() { ${SUDO[@]+"${SUDO[@]}"} "$@"; }
PACKAGES=(clang lld cmake ninja-build python3 qt6-base-dev libqt6svg6-dev qt6-qpa-plugins libssl-dev
  nasm autoconf automake libtool pkg-config zlib1g-dev libgl1-mesa-dev
  openssh-server xvfb dbus file desktop-file-utils libxkbcommon-x11-0 libxcb-cursor0
  libxcb-icccm4 libxcb-image0 libxcb-keysyms1 libxcb-randr0 libxcb-render-util0 libxcb-shape0 "$@")
missing() { for p in "${PACKAGES[@]}"; do dpkg-query -W -f '${Status}' "$p" 2>/dev/null | grep -q '^install ok installed' || echo "$p"; done; }
OPTIONS=(-y --no-install-recommends -o Acquire::Retries=5 -o Acquire::http::Timeout=20)

CACHE="${DEB_CACHE:-}"
if [ -n "$CACHE" ] && ls "$CACHE"/*.deb >/dev/null 2>&1; then
  echo "==> from the cache: $(ls "$CACHE"/*.deb | wc -l) packages"
  root apt-get install "${OPTIONS[@]}" --allow-downgrades "$(cd "$CACHE" && pwd)"/*.deb || echo "==> the cached packages do not fit this system"
fi
if [ -n "$(missing)" ]; then
  echo "==> to download: $(missing | tr '\n' ' ')"
  KEEP=()
  if [ -n "$CACHE" ]; then
    mkdir -p "$CACHE/partial"; rm -f "$CACHE"/*.deb
    KEEP=(-o "Dir::Cache::archives=$(cd "$CACHE" && pwd)" -o APT::Keep-Downloaded-Packages=true)
  fi
  root apt-get update -o Acquire::Languages=none -o Acquire::Retries=5
  root apt-get install "${OPTIONS[@]}" ${KEEP[@]+"${KEEP[@]}"} "${PACKAGES[@]}"
  if [ -n "$CACHE" ]; then root rm -rf "$CACHE/partial" "$CACHE/lock"; root chown -R "$(id -u):$(id -g)" "$CACHE"; fi
fi
