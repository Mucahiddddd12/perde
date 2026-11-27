#!/usr/bin/env bash
# Fetches the MSVC CRT + Windows SDK headers/libs with xwin (accepting Microsoft's licence) into build/xwin,
# for cross-compiling the Windows build with clang-cl on Linux.
set -euo pipefail
cd "$(dirname "$0")/.."
VER=0.10.0
TOOLS=build/tools
mkdir -p "$TOOLS"
if [ ! -x "$TOOLS/xwin" ]; then
  curl -sSL -o "$TOOLS/xwin.tar.gz" "https://github.com/Jake-Shadle/xwin/releases/download/$VER/xwin-$VER-x86_64-unknown-linux-musl.tar.gz"
  tar -xzf "$TOOLS/xwin.tar.gz" -C "$TOOLS"
  cp "$TOOLS/xwin-$VER-x86_64-unknown-linux-musl/xwin" "$TOOLS/xwin"
fi
if [ ! -d build/xwin/crt ]; then
  "$TOOLS/xwin" --accept-license --arch x86_64 --cache-dir build/xwin-cache splat --output build/xwin
  rm -rf build/xwin-cache
fi
# Library names JUCE links with that differ in case from the SDK files (Linux is case-sensitive).
for pair in D2d1:d2d1 DComp:dcomp DbgHelp:dbghelp Dwrite:dwrite; do
  ln -sf "${pair#*:}.lib" "build/xwin/sdk/lib/um/x86_64/${pair%%:*}.lib"
done
echo "xwin ready: $(pwd)/build/xwin"
