#!/usr/bin/env bash
# Builds the hand-off zips in dist/: the Windows plugin (VST3 + standalone + Turkish guide) and the source.
# Requires a finished Windows build (scripts/build_windows.sh) and a clean commit of perde/.
set -euo pipefail
cd "$(dirname "$0")/.."
VER=1.0.0
WIN=build/windows/plugin/Perde_artefacts/Release
STAGE=build/package/Perde-$VER-Windows-x64
mkdir -p dist "$STAGE"
cp -R "$WIN/VST3/Perde.vst3" "$STAGE/"
cp "$WIN/Standalone/Perde.exe" "$STAGE/"
cp docs/KURULUM.md "$STAGE/KURULUM.md"
cat > "$STAGE/NOTICE.txt" <<'TXT'
Perde 1.0.0 - real-time vocal pitch correction (VST3 + standalone), Windows x64.
Built with the JUCE framework (https://juce.com), used here under the AGPLv3; the complete source
code of this build is in Perde-1.0.0-source.zip. VST is a trademark of Steinberg Media Technologies GmbH.
TXT
(cd build/package && zip -qr -FS "../../dist/Perde-$VER-Windows-x64.zip" "Perde-$VER-Windows-x64")
git -C .. archive --format=zip --prefix="Perde-$VER-source/" -o "perde/dist/Perde-$VER-source.zip" HEAD:perde
# self-check: the expected files are inside
unzip -l "dist/Perde-$VER-Windows-x64.zip" | grep -q "Perde.vst3/Contents/x86_64-win/Perde.vst3"
unzip -l "dist/Perde-$VER-Windows-x64.zip" | grep -q "Perde.exe"
unzip -l "dist/Perde-$VER-Windows-x64.zip" | grep -q "KURULUM.md"
unzip -l "dist/Perde-$VER-source.zip" | grep -q "core/src/Engine.cpp"
ls -la dist
