#!/usr/bin/env bash
# Cross-compiles the Windows x64 build (VST3, Standalone, tests, tools) into build/windows.
set -euo pipefail
cd "$(dirname "$0")/.."
[ -d build/xwin/crt ] || scripts/setup_xwin.sh
cmake -S . -B build/windows -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-windows-clangcl.cmake "$@" >/dev/null
cmake --build build/windows --parallel
