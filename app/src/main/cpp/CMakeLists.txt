cmake_minimum_required(VERSION 3.22.1)
project(neonrift LANGUAGES CXX)

add_library(neonrift SHARED
    native-lib.cpp
    game/Game.cpp game/Relics.cpp game/WeaponProcs.cpp game/SkinAbilities.cpp game/Dash.cpp game/Extras.cpp
    game/Player.cpp
    game/Enemies.cpp
    game/Bosses.cpp
    game/EnemyAI.cpp
    game/StoryEnemies.cpp
    game/WaveThemes.cpp
    game/StoryBosses.cpp
    game/Companions.cpp
    game/Weapons.cpp
    game/Synergy.cpp
    game/Bullets.cpp
    game/Orbs.cpp
    game/Progression.cpp
    game/Hazards.cpp
    game/Challenges.cpp
    game/ChallengeRun.cpp
    game/RunSave.cpp
    game/Meta.cpp
    game/Areas.cpp
    game/Fx.cpp
    game/Renderer.cpp
    game/render/Image.cpp
    game/art/Canvas2D.cpp game/art/EnemyArt.cpp game/art/ShipArt.cpp game/art/ArtAtlas.cpp
    game/render/Texture.cpp
    game/render/BossArt.cpp
    audio/Mixer.cpp
    audio/AudioBridge.cpp
    audio/AudioEngine.cpp
    audio/OggDecoder.cpp
    audio/Music.cpp
    audio/SfxSynth.cpp)
target_include_directories(neonrift PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(neonrift PRIVATE cxx_std_17)

# PERF: the debug APK (what CI publishes as neon-rift-native-debug, applicationId ...dev) used to be compiled with -O0
# (Android Gradle runs CMake with CMAKE_BUILD_TYPE=Debug and nothing here raised it). Unoptimised std::vector/lambda code made the
# render pass cost ~14 ms per frame on a phone (overlay: "ren 14.2"), leaving no headroom for a 16.7 ms frame -> late frames and stutter
# while the FPS counter still read 59. Target compile options come AFTER CMAKE_CXX_FLAGS_DEBUG on the compile line, so this -O2 wins in
# debug and is identical to what release already uses. The host tests build with -O1, so optimised code is exercised there too.
target_compile_options(neonrift PRIVATE -O2)

find_library(android-lib android)
find_library(log-lib log)
find_library(gles-lib GLESv3)
find_library(egl-lib EGL)

# Google Play (Android 15+ devices with 16 KB memory pages): every native library must be 16 KB aligned (NDK r27 still defaults to 4 KB).
target_link_options(neonrift PRIVATE -Wl,-z,max-page-size=16384)

target_link_libraries(neonrift
    ${android-lib}
    ${log-lib}
    ${gles-lib}
    ${egl-lib}
    ${CMAKE_DL_LIBS}  # AAudio is loaded with dlopen() (audio/AudioEngine.cpp)
)
