// Source-faithful native settings layout manifest.
// Ported from the original index.html settings panel and js/ui/settings.js.
// This is data for the C++/OpenGL ES renderer; it is not a replacement UI.
#pragma once

#include <array>
#include <cstdint>

namespace neon::settings_ui {

enum class Tab : uint8_t { Sound, Graphics, Controls, General };
enum class Widget : uint8_t { Toggle, Slider, Segmented, Choice, Action };
enum class Group : uint8_t {
    SoundMain, MusicStyle, MusicVolume, EffectsVolume,
    GraphicsResolution, FrameRate, AutoQuality,
    ControlMode, JoystickPosition, DirectSensitivity, ButtonOpacity, ButtonSize, HudEditor,
    Language, Difficulty, Vibration, AutoDash, AutoPause, AutoPauseConditions
};

struct TabDef {
    Tab id;
    const char* i18nKey;
};

inline constexpr std::array<TabDef, 4> kTabs{{
    {Tab::Sound, "stgTab_sound"},
    {Tab::Graphics, "stgTab_gfx"},
    {Tab::Controls, "stgTab_controls"},
    {Tab::General, "stgTab_general"},
}};

struct ControlDef {
    Group group;
    Tab tab;
    Widget widget;
    const char* id;
    const char* labelKey;
    int minimum;
    int maximum;
    int step;
    int defaultValue;
};

// Ranges, defaults, IDs, and translation keys mirror the original HTML controls.
// Toggle values are represented as 0/1. Segmented and choice values use stable
// indices matching the original data-* values.
inline constexpr std::array<ControlDef, 19> kControls{{
    {Group::SoundMain, Tab::Sound, Widget::Toggle, "soundToggle", "sound", 0, 1, 1, 1},
    {Group::SoundMain, Tab::Sound, Widget::Toggle, "musicToggle", "music", 0, 1, 1, 1},
    {Group::MusicStyle, Tab::Sound, Widget::Segmented, "musicStyleSeg", "musicStyle", 0, 2, 1, 1},
    {Group::MusicVolume, Tab::Sound, Widget::Slider, "musicVolume", "musicVolume", 0, 100, 5, 35},
    {Group::EffectsVolume, Tab::Sound, Widget::Slider, "sfxVolume", "sfxVolume", 0, 100, 5, 90},

    {Group::GraphicsResolution, Tab::Graphics, Widget::Slider, "gfxResolution", "gfxResolution", 0, 100, 5, 50},
    {Group::FrameRate, Tab::Graphics, Widget::Toggle, "fpsCapToggle", "fpsCap", 0, 1, 1, 0},
    {Group::AutoQuality, Tab::Graphics, Widget::Toggle, "autoQualityToggle", "autoQuality", 0, 1, 1, 1},

    {Group::ControlMode, Tab::Controls, Widget::Segmented, "controlTypeSelector", "controlType_title", 0, 2, 1, 0},
    {Group::JoystickPosition, Tab::Controls, Widget::Choice, "joystickPosition", "joyPos_title", 0, 1, 1, 0},
    {Group::DirectSensitivity, Tab::Controls, Widget::Slider, "directSensitivity", "directSensitivity", 50, 500, 10, 100},
    {Group::ButtonOpacity, Tab::Controls, Widget::Slider, "buttonsOpacity", "buttonsOpacity", 20, 100, 5, 100},
    {Group::ButtonSize, Tab::Controls, Widget::Slider, "buttonsSize", "buttonsSize", 60, 150, 5, 100},
    {Group::HudEditor, Tab::Controls, Widget::Action, "hudEditBtn", "hudEdit_btn", 0, 0, 0, 0},

    {Group::Language, Tab::General, Widget::Choice, "languageBtn", "language", 0, 11, 1, 0},
    {Group::Difficulty, Tab::General, Widget::Segmented, "diffSeg", "difficulty", 0, 2, 1, 0},
    {Group::Vibration, Tab::General, Widget::Toggle, "vibToggle", "vibration", 0, 1, 1, 1},
    {Group::AutoDash, Tab::General, Widget::Toggle, "dashAutoToggle", "dash_title", 0, 1, 1, 0},
    {Group::AutoPause, Tab::General, Widget::Toggle, "autoPauseToggle", "autoPause_title", 0, 1, 1, 1},
}};

struct SubToggleDef {
    const char* id;
    const char* labelKey;
};

inline constexpr std::array<SubToggleDef, 3> kAutoPauseConditions{{
    {"autoPauseBlur", "autoPause_blur"},
    {"autoPauseVis", "autoPause_visibility"},
    {"autoPauseAudio", "autoPause_audio"},
}};

inline constexpr const char* kMusicStyleValues[3] = {"calm", "classic", "rhythm"};
inline constexpr const char* kControlModeValues[3] = {
    "joystick-static", "direct-touch", "joystick-dynamic"
};
inline constexpr const char* kJoystickPositionValues[2] = {"left", "right"};
inline constexpr const char* kDifficultyValues[3] = {"normal", "hard", "nightmare"};

// The original resolution slider is piecewise: 0..50 => 0.50x..1.00x,
// 50..100 => 1.00x..2.00x. Keep the mapping identical to settings.js.
inline float resolutionFromSlider(int value) {
    if (value < 0) value = 0;
    if (value > 100) value = 100;
    const float v = value <= 50
        ? 0.5f + (static_cast<float>(value) / 50.0f) * 0.5f
        : 1.0f + (static_cast<float>(value - 50) / 50.0f);
    return static_cast<float>(static_cast<int>(v * 100.0f + 0.5f)) / 100.0f;
}

inline int sliderFromResolution(float resolution) {
    const float value = resolution <= 1.0f
        ? (resolution - 0.5f) / 0.5f * 50.0f
        : 50.0f + (resolution - 1.0f) * 50.0f;
    int result = static_cast<int>(value + (value >= 0.0f ? 0.5f : -0.5f));
    if (result < 0) result = 0;
    if (result > 100) result = 100;
    return result;
}

} // namespace neon::settings_ui
