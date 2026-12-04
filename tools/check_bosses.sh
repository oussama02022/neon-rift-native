#!/usr/bin/env bash
# Runs tools/check_bosses.js against js/core/config.js, js/core/storyConfig.js and js/entities/boss.js read from neon-rift.zip
# in the repo root (nothing is extracted into the repo).   bash tools/check_bosses.sh
set -euo pipefail
cd "$(dirname "$0")/.."
ZIP=neon-rift.zip
[ -f "$ZIP" ] || { echo "$ZIP not found in repo root"; exit 2; }
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
unzip -q -o "$ZIP" '*js/core/config.js' '*js/core/storyConfig.js' '*js/entities/boss.js' -d "$TMP"
CFG=$(find "$TMP" -path '*js/core/config.js' | head -1)
node tools/check_bosses.js "$CFG"
