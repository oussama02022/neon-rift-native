// Source-faithful settings state extracted from the original Neon Rift DOM and JS.
// UI layout and platform side effects are implemented by the native settings view/Android bridge.
#pragma once

#include <algorithm>
#include <cmath>
#include <string>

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
    bool openedFromHud = false; // controls whether the original "back to menu" action is visible

    // #sound pane — original defaults and HTML range attributes.
    bool audioOn = true;
    bool musicOn = true;
    MusicStyle musicStyle = MusicStyle::Classic;
    int musicVolume = 35; // 0..100, step 5
    int sfxVolume = 90;   // 0..100, step 5
    bool vibration = true;

    // #gfx pane.
    int gfxResolutionSlider = 50; // 0..100, step 5; piecewise 0.5x..2.0x, 50 => 1.0x
    bool fpsCap30 = false;        // toggle switches render cap between 60 and 30
    bool autoQuality = true;

    // #controls pane.
    ControlMode controlMode = ControlMode::JoystickStatic;
    JoystickPosition joystickPosition = JoystickPosition::Left;
    int directSensitivity = 100; // 50..500, step 10
    int buttonsOpacity = 100;    // 20..100, step 5
    int buttonsSize = 100;       // 60..150, step 5

    // #general pane. Difficulty and auto-dash are owned by their original systems.
    std::string language = "ar";
    Difficulty difficulty = Difficulty::Normal;
    bool autoDash = false;
    AutoPauseSettings autoPause;

    static float resolutionFromSlider(int value) {
        value = std::clamp(value, 0, 100);
        const float r = value <= 50
            ? 0.5f + (value / 50.0f) * 0.5f
            : 1.0f + ((value - 50) / 50.0f);
        return std::round(r * 100.0f) / 100.0f;
    }

    static int sliderFromResolution(float resolution) {
        const float v = resolution <= 1.0f
            ? (resolution - 0.5f) / 0.5f * 50.0f
            : 50.0f + (resolution - 1.0f) * 50.0f;
        return std::clamp(static_cast<int>(std::round(v)), 0, 100);
    }

    static float normalized(int percent) {
        return std::clamp(percent, 0, 100) / 100.0f;
    }
};

} // namespace neon
