#!/usr/bin/env bash
# Installs the Linux packages needed to build and test Perde (JUCE GUI deps + Xvfb for headless GUI tests).
set -euo pipefail
SUDO=""; [ "$(id -u)" -ne 0 ] && SUDO="sudo"
$SUDO apt-get update -qq
DEBIAN_FRONTEND=noninteractive $SUDO apt-get install -y -qq \
  libasound2-dev libfreetype-dev libfontconfig1-dev libx11-dev libxrandr-dev \
  libxinerama-dev libxcursor-dev libxext-dev libxcomposite-dev libxi-dev libxrender-dev xvfb xauth >/dev/null
echo "linux deps ok"
