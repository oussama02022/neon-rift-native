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
    audio/Mixer.cpp
    audio/AudioBridge.cpp
    audio/AudioEngine.cpp
    audio/OggDecoder.cpp
    audio/Music.cpp
    audio/SfxSynth.cpp)
target_include_directories(neonrift PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(neonrift PRIVATE cxx_std_17)

find_library(android-lib android)
find_library(log-lib log)
find_library(gles-lib GLESv3)
find_library(egl-lib EGL)

target_link_libraries(neonrift
    ${android-lib}
    ${log-lib}
    ${gles-lib}
    ${egl-lib}
    ${CMAKE_DL_LIBS}  # AAudio is loaded with dlopen() (audio/AudioEngine.cpp)
)
