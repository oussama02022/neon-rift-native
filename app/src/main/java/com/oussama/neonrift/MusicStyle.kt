package com.oussama.neonrift

import android.content.Context

/** Settings "musicStyle" (calm / classic / rhythm) -> the suffix of the music files in assets/music. */
object MusicStyle {
    fun suffix(c: Context): String = when (SettingsStore.str(c, "musicStyle")) { "calm" -> "_calm"; "rhythm" -> "_rhythm"; else -> "" }
}
