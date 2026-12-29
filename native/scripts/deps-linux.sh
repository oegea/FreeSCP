#!/usr/bin/env bash
# Everything needed to build, test and package FreeSCP on Ubuntu 22.04 / Debian 12 or newer.
# Usage: native/scripts/deps-linux.sh [more packages ...]
set -euo pipefail
SUDO=(); [ "$(id -u)" = 0 ] || SUDO=(sudo)
${SUDO[@]+"${SUDO[@]}"} apt-get update
${SUDO[@]+"${SUDO[@]}"} apt-get install -y --no-install-recommends \
  clang lld cmake ninja-build python3 qt6-base-dev libqt6svg6-dev qt6-qpa-plugins libssl-dev \
  nasm autoconf automake libtool pkg-config zlib1g-dev libgl1-mesa-dev \
  openssh-server xvfb file desktop-file-utils libxkbcommon-x11-0 libxcb-cursor0 \
  libxcb-icccm4 libxcb-image0 libxcb-keysyms1 libxcb-randr0 libxcb-render-util0 libxcb-shape0 "$@"
