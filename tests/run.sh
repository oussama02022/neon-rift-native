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

echo "== enemyai_test =="
g++ $FLAGS -I$G tests/enemyai_test.cpp $UNITS -o "$OUT/enemyai_test"
"$OUT/enemyai_test"

echo "== storycarry_test =="
g++ $FLAGS -I$G tests/storycarry_test.cpp $UNITS -o "$OUT/storycarry_test"
"$OUT/storycarry_test"

echo "== storyboss_test =="
g++ $FLAGS -I$G tests/storyboss_test.cpp $UNITS -o "$OUT/storyboss_test"
"$OUT/storyboss_test"

echo "== companions_test =="
g++ $FLAGS -I$G tests/companions_test.cpp $UNITS -o "$OUT/companions_test"
"$OUT/companions_test"

echo "== challenges_test =="
g++ $FLAGS -I$G tests/challenges_test.cpp $G/Challenges.cpp -o "$OUT/challenges_test"
"$OUT/challenges_test"

echo "== meta_test =="
g++ $FLAGS -I$G tests/meta_test.cpp $UNITS -o "$OUT/meta_test"
"$OUT/meta_test"
echo "== runsave_test =="
g++ $FLAGS -I$G tests/runsave_test.cpp $UNITS -o "$OUT/runsave_test"
"$OUT/runsave_test"
echo "== challengerun_test =="
g++ $FLAGS -I$G tests/challengerun_test.cpp $UNITS -o "$OUT/challengerun_test"
"$OUT/challengerun_test"

echo "== hazards_test =="
g++ $FLAGS -I$G tests/hazards_test.cpp $UNITS -o "$OUT/hazards_test"
"$OUT/hazards_test"

echo "== areas_test =="
g++ $FLAGS -I$G tests/areas_test.cpp $UNITS -o "$OUT/areas_test"
"$OUT/areas_test"

echo "== perks_test =="
g++ $FLAGS -I$G tests/perks_test.cpp $UNITS -o "$OUT/perks_test"
"$OUT/perks_test"

echo "== bosses_test =="
g++ $FLAGS -I$G tests/bosses_test.cpp $UNITS -o "$OUT/bosses_test"
"$OUT/bosses_test"

echo "== synergy_test =="
g++ $FLAGS -Iapp/src/main/cpp -I$G tests/synergy_test.cpp $UNITS -o "$OUT/synergy_test"
"$OUT/synergy_test"

echo "== weaponprocs_test =="
g++ $FLAGS -Iapp/src/main/cpp -I$G tests/weaponprocs_test.cpp $UNITS -o "$OUT/weaponprocs_test"
"$OUT/weaponprocs_test"

echo "== rarity_test =="
g++ $FLAGS -Iapp/src/main/cpp -I$G tests/rarity_test.cpp $UNITS -o "$OUT/rarity_test"
"$OUT/rarity_test"

echo "== skins_test =="
g++ $FLAGS -Iapp/src/main/cpp -I$G tests/skins_test.cpp $UNITS -o "$OUT/skins_test"
"$OUT/skins_test"

echo "== cues_test =="
g++ $FLAGS -Iapp/src/main/cpp -I$G tests/cues_test.cpp $UNITS -o "$OUT/cues_test"
"$OUT/cues_test"

echo "== controls_test =="
g++ $FLAGS -Iapp/src/main/cpp -I$G tests/controls_test.cpp $UNITS -o "$OUT/controls_test"
"$OUT/controls_test"

echo "== stress_test =="
g++ -std=c++17 -O2 -Wall -Wextra -Iapp/src/main/cpp -I$G tests/stress_test.cpp $UNITS -o "$OUT/stress_test"
"$OUT/stress_test"

echo "== relics_test =="
g++ $FLAGS -Iapp/src/main/cpp -I$G tests/relics_test.cpp $UNITS -o "$OUT/relics_test"
"$OUT/relics_test"

echo "== difficulty_test =="
g++ $FLAGS -I$G tests/difficulty_test.cpp $UNITS -o "$OUT/difficulty_test"
"$OUT/difficulty_test"

echo "== hitstop_test =="
g++ $FLAGS -I$G tests/hitstop_test.cpp $UNITS -o "$OUT/hitstop_test"
"$OUT/hitstop_test"

echo "== spatial_grid_test =="
g++ $FLAGS -I$G tests/spatial_grid_test.cpp -o "$OUT/spatial_grid_test"
"$OUT/spatial_grid_test"

echo "== texture_test =="
g++ $FLAGS -I$G/render tests/texture_test.cpp $G/render/Image.cpp -o "$OUT/texture_test"
"$OUT/texture_test"

AU=app/src/main/cpp/audio
echo "== audio_test =="
g++ $FLAGS -Iapp/src/main/cpp -I$G tests/audio_test.cpp $AU/*.cpp $UNITS -o "$OUT/audio_test"
"$OUT/audio_test"

echo "== ogg_test =="
g++ $FLAGS -Iapp/src/main/cpp tests/ogg_test.cpp $AU/OggDecoder.cpp $AU/Mixer.cpp $AU/SfxSynth.cpp -o "$OUT/ogg_test"
"$OUT/ogg_test"

echo "== music_test =="
g++ $FLAGS -Iapp/src/main/cpp tests/music_test.cpp $AU/Music.cpp $AU/OggDecoder.cpp $AU/Mixer.cpp $AU/SfxSynth.cpp -o "$OUT/music_test"
"$OUT/music_test"

echo "== synth_test =="
g++ $FLAGS -Iapp/src/main/cpp tests/synth_test.cpp $AU/SfxSynth.cpp $AU/Mixer.cpp $AU/OggDecoder.cpp $AU/AudioBridge.cpp -o "$OUT/synth_test"
"$OUT/synth_test"

echo "== art_test =="
g++ $FLAGS -Iapp/src/main/cpp/game -Iapp/src/main/cpp/game/art tests/art_test.cpp app/src/main/cpp/game/art/Canvas2D.cpp app/src/main/cpp/game/art/EnemyArt.cpp app/src/main/cpp/game/art/ShipArt.cpp app/src/main/cpp/game/art/ArtAtlas.cpp -o "$OUT/art_test"
"$OUT/art_test"

echo "== check_no_cheats (X6) =="
bash tools/check_no_cheats.sh

echo "ALL HOST TESTS PASSED"
