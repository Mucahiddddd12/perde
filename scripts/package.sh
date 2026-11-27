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
cp docs/KURULUM.md "$STAGE/KURULUM.txt"   # opens in Notepad from the installer
cat > "$STAGE/NOTICE.txt" <<'TXT'
Perde 1.0.0 - real-time vocal pitch correction (VST3 + standalone), Windows x64.
Built with the JUCE framework (https://juce.com), used here under the AGPLv3; the complete source
code of this build is in Perde-1.0.0-source.zip. VST is a trademark of Steinberg Media Technologies GmbH.
TXT
(cd build/package && zip -qr -FS "../../dist/Perde-$VER-Windows-x64.zip" "Perde-$VER-Windows-x64")
# Windows installer (NSIS)
makensis -V2 -DVERSION="$VER" -DSRC="$(pwd)/$STAGE" -DOUTFILE="$(pwd)/dist/Perde-$VER-Setup.exe" scripts/installer/perde.nsi
git -C .. archive --format=zip --prefix="Perde-$VER-source/" -o "perde/dist/Perde-$VER-source.zip" HEAD:perde
# self-check: the expected files are inside (grep reads everything, so pipefail sees no SIGPIPE)
has() { unzip -Z1 "$1" | grep -F "$2" > /dev/null || { echo "missing $2 in $1"; exit 1; }; }
has "dist/Perde-$VER-Windows-x64.zip" "Perde.vst3/Contents/x86_64-win/Perde.vst3"
has "dist/Perde-$VER-Windows-x64.zip" "Perde.exe"
has "dist/Perde-$VER-Windows-x64.zip" "KURULUM.md"
has "dist/Perde-$VER-source.zip" "core/src/Engine.cpp"
[ -s "dist/Perde-$VER-Setup.exe" ] || { echo "installer missing"; exit 1; }
ls -la dist
