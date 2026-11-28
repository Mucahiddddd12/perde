#!/usr/bin/env bash
# Builds the release files in dist/ from the Linux cross-build (scripts/build_windows.sh):
# the installer, the manual-install zip (Perde.vst3 + Turkish guide) and the source zip.
# The release that goes to the owner is built natively on Windows by CI instead
# (scripts/package_windows.ps1, tested by scripts/test_installer_windows.ps1).
set -euo pipefail
cd "$(dirname "$0")/.."
VER=$(sed -n 's/^project(Perde VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)
WIN=build/windows/plugin/Perde_artefacts/Release
STAGE=build/package/Perde-$VER-Windows-x64
rm -f "dist/Perde-$VER-Windows-x64.zip"
mkdir -p dist "$STAGE"
cp -R "$WIN/VST3/Perde.vst3" "$STAGE/"
cp docs/KURULUM.md "$STAGE/KURULUM.txt"   # opens in Notepad
cp scripts/installer/NOTICE.txt "$STAGE/"
(cd "$STAGE" && zip -qr "../../../dist/Perde-$VER-Windows-x64.zip" Perde.vst3 KURULUM.txt NOTICE.txt)
makensis -V2 -INPUTCHARSET UTF8 -DVERSION="$VER" -DSRC="$(pwd)/$STAGE" -DOUTFILE="$(pwd)/dist/Perde-$VER-Kurulum.exe" scripts/installer/perde.nsi
git archive --format=zip --prefix="Perde-$VER-source/" -o "dist/Perde-$VER-source.zip" HEAD
# self-check: the expected files are inside (grep reads everything, so pipefail sees no SIGPIPE)
has() { unzip -Z1 "$1" | grep -F "$2" > /dev/null || { echo "missing $2 in $1"; exit 1; }; }
has "dist/Perde-$VER-Windows-x64.zip" "Perde.vst3/Contents/x86_64-win/Perde.vst3"
has "dist/Perde-$VER-Windows-x64.zip" "KURULUM.txt"
if unzip -Z1 "dist/Perde-$VER-Windows-x64.zip" | grep -qx 'Perde.exe'; then echo "standalone must not ship"; exit 1; fi
has "dist/Perde-$VER-source.zip" "core/src/Engine.cpp"
[ -s "dist/Perde-$VER-Kurulum.exe" ] || { echo "installer missing"; exit 1; }
ls -la dist
