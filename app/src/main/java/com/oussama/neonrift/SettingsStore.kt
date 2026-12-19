package com.oussama.neonrift

import android.content.Context

/** Persistent player settings (same keys/defaults as the original settings panel). */
object SettingsStore {
    private val boolDefaults = mapOf(
        "sound" to true, "music" to true, "haptics" to true, "synergies" to true,
        "dashAuto" to false, "autoPause" to true, "autoPauseBlur" to true, "autoPauseVisibility" to true, "autoPauseAudio" to true
    )
    private val intDefaults = mapOf(
        "musicVolume" to 35, "sfxVolume" to 90, "sfxPlayerVolume" to 100, "sfxEnemyVolume" to 100, "sfxCompanionVolume" to 100, "sfxUiVolume" to 100, "synCombosFound" to 0, "shakeIntensity" to 100,
        "directSensitivity" to 100, "buttonsOpacity" to 100, "buttonsSize" to 100
    )
    private val strDefaults = mapOf(
        "controlType" to "joystick-dynamic", "joyPos" to "left", "fireMode" to "auto", "difficulty" to "normal"
    )
    private fun prefs(c: Context) = c.getSharedPreferences("neon_settings", Context.MODE_PRIVATE)
    fun bool(c: Context, k: String) = prefs(c).getBoolean(k, boolDefaults[k] ?: false)
    fun int(c: Context, k: String) = prefs(c).getInt(k, intDefaults[k] ?: 0)
    fun str(c: Context, k: String) = prefs(c).getString(k, strDefaults[k] ?: "") ?: ""
    fun setBool(c: Context, k: String, v: Boolean) = prefs(c).edit().putBoolean(k, v).apply()
    fun setInt(c: Context, k: String, v: Int) = prefs(c).edit().putInt(k, v).apply()
    fun setStr(c: Context, k: String, v: String) = prefs(c).edit().putString(k, v).apply()
}
