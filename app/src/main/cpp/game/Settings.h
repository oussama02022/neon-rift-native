// Source-faithful settings state extracted from the original Neon Rift DOM and JS.
// Rendering and Android side effects are connected by the native settings screen/bridge.
#pragma once

#include <algorithm>
#include <cmath>
#include <string>

#include "SettingsLayout.h"

namespace neon {

enum class SettingsTab { Sound, Graphics, Controls, General };
enum class ControlMode { JoystickStatic, DirectTouch, JoystickDynamic };
enum class MusicStyle { Calm, Classic, Rhythm };
enum class JoystickPosition { Left, Right };
enum class Difficulty { Normal, Hard, Nightmare };

struct AutoPauseSettings {
    bool enabled = true;
    bool onBlur = true;
    bool onVisibilityChange = true;
    bool onAudioInterruption = true;
};

struct Settings {
    SettingsTab tab = SettingsTab::Sound;
    bool openedFromHud = false;

    // Sound pane: defaults and ranges from the original settings.js.
    bool audioOn = true;
    bool musicOn = true;
    MusicStyle musicStyle = MusicStyle::Classic;
    int musicVolume = 35; // 0..100, step 5
    int sfxVolume = 90;   // 0..100, step 5
    bool vibration = true;

    // Graphics pane.
    int gfxResolutionSlider = 50; // 0..100, step 5; 50 => 1.0x
    bool fpsCap30 = false;
    bool autoQuality = true;

    // Controls pane.
    ControlMode controlMode = ControlMode::JoystickStatic;
    JoystickPosition joystickPosition = JoystickPosition::Left;
    int directSensitivity = 100; // 50..500, step 10
    int buttonsOpacity = 100;    // 20..100, step 5
    int buttonsSize = 100;       // 60..150, step 5

    // General pane.
    std::string language = "ar";
    Difficulty difficulty = Difficulty::Normal;
    bool autoDash = false;
    AutoPauseSettings autoPause;

    static float resolutionFromSlider(int value) {
        return settings_ui::resolutionFromSlider(value);
    }

    static int sliderFromResolution(float resolution) {
        return settings_ui::sliderFromResolution(resolution);
    }

    static float normalized(int percent) {
        return std::clamp(percent, 0, 100) / 100.0f;
    }
};

} // namespace neon
