#!/usr/bin/env bash
# Runs tools/check_data.js against js/core/{config,storyConfig}.js and js/systems/expansion.js read from neon-rift.zip in the repo root (nothing is extracted into the repo).
#   bash tools/check_data.sh
set -euo pipefail
cd "$(dirname "$0")/.."
ZIP=neon-rift.zip
[ -f "$ZIP" ] || { echo "$ZIP not found in repo root"; exit 2; }
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
unzip -q -o "$ZIP" '*js/core/config.js' '*js/core/storyConfig.js' '*js/systems/expansion.js' '*js/systems/rebalance.js' '*js/systems/waveEvents.js' '*js/ui/levelup.js' -d "$TMP"
CFG=$(find "$TMP" -path '*js/core/config.js' | head -1)
node tools/check_data.js "$CFG"
