// Settings model ported from the original js/ui/settings.js and index.html #settings.
// Keep this model source-faithful: UI rendering and Android platform effects are adapters.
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

    // Original JS defaults: audioOn/musicOn default true; musicVolume .35; sfxVolume .9.
    bool audioOn = true;
    bool musicOn = true;
    MusicStyle musicStyle = MusicStyle::Classic;
    int musicVolume = 35; // HTML range 0..100 step 5
    int sfxVolume = 90;   // HTML range 0..100 step 5

    // gfxResolution HTML slider 0..100 step 5, maps piecewise to 0.5x..2.0x.
    int gfxResolutionSlider = 50;
    bool fpsCap30 = false;
    bool autoQuality = true;

    ControlMode controlMode = ControlMode::JoystickStatic;
    JoystickPosition joystickPosition = JoystickPosition::Left;
    int directSensitivity = 100; // HTML range 50..500 step 10
    int buttonsOpacity = 100;    // HTML range 20..100 step 5
    int buttonsSize = 100;       // HTML range 60..150 step 5

    std::string language = "ar";
    Difficulty difficulty = Difficulty::Normal;
    bool vibration = true;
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
