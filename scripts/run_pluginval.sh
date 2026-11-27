#!/usr/bin/env bash
# Downloads pluginval (Tracktion, GPLv3 tool, used only for testing) and validates the Linux VST3.
# Usage: scripts/run_pluginval.sh [path/to/Perde.vst3] [extra pluginval args]
set -euo pipefail
cd "$(dirname "$0")/.."
TOOLS=build/tools
PV="$TOOLS/pluginval"
if [ ! -x "$PV" ]; then
  mkdir -p "$TOOLS"
  curl -sSL -o "$TOOLS/pluginval_Linux.zip" https://github.com/Tracktion/pluginval/releases/download/v1.0.4/pluginval_Linux.zip
  (cd "$TOOLS" && unzip -o -q pluginval_Linux.zip)
  chmod +x "$PV"
fi
PLUGIN="${1:-build/linux/plugin/Perde_artefacts/Release/VST3/Perde.vst3}"
shift || true
xvfb-run -a "$PV" --strictness-level 10 --validate-in-process --timeout-ms 600000 "$@" --validate "$PLUGIN"
