#!/usr/bin/env bash
# One entry point for all host tests (no GL, no Android):  bash tests/run.sh
# Builds every simulation unit (everything in game/ except the GL renderer) and runs each test; any failure stops the run.
# When you add a test file to tests/, add it here (and keep CI + docs/ROADMAP.md in sync).
set -euo pipefail
cd "$(dirname "$0")/.."

FLAGS="-std=c++17 -O1 -Wall -Wextra"
G=app/src/main/cpp/game
OUT="${TMPDIR:-/tmp}/neon-tests"
mkdir -p "$OUT"
UNITS=$(ls $G/*.cpp | grep -v Renderer.cpp)

echo "== sim_test =="
g++ $FLAGS -I$G tests/sim_test.cpp $UNITS -o "$OUT/sim_test"
"$OUT/sim_test"

echo "== determinism_test =="
g++ $FLAGS -I$G tests/determinism_test.cpp $UNITS -o "$OUT/determinism_test"
"$OUT/determinism_test"

echo "== enemies_test =="
g++ $FLAGS -I$G tests/enemies_test.cpp $UNITS -o "$OUT/enemies_test"
"$OUT/enemies_test"

echo "== texture_test =="
g++ $FLAGS -I$G/render tests/texture_test.cpp $G/render/Image.cpp -o "$OUT/texture_test"
"$OUT/texture_test"

echo "ALL HOST TESTS PASSED"
