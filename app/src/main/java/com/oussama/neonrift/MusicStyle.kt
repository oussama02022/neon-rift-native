package com.oussama.neonrift

import android.content.Context

/** Owner: the music-style option was removed; only the original ("classic") tracks exist, so the file suffix is always empty. */
object MusicStyle {
    @Suppress("UNUSED_PARAMETER")
    fun suffix(c: Context): String = ""
}
