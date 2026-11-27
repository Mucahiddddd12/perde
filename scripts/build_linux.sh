#!/usr/bin/env bash
# Configure + build the Linux development build in build/linux.
# Usage: scripts/build_linux.sh [extra cmake -D options]
set -euo pipefail
cd "$(dirname "$0")/.."
cmake -S . -B build/linux -G Ninja -DCMAKE_BUILD_TYPE=Release "$@" >/dev/null
cmake --build build/linux --parallel
