package com.oussama.neonrift

import android.content.Context

/** Stores the native story state text (request 14). Prefs file "neon_storystate"; SaveManager backup coverage is request 18. */
object StoryStateStore {
    private const val FILE = "neon_storystate"
    private const val KEY = "text"

    fun restore(c: Context) {
        try {
            val t = c.getSharedPreferences(FILE, Context.MODE_PRIVATE).getString(KEY, null) ?: return
            NativePlatform.nativeStoryLoad(t)
        } catch (_: Throwable) { }
    }

    fun persist(c: Context) {
        try {
            c.getSharedPreferences(FILE, Context.MODE_PRIVATE).edit().putString(KEY, NativePlatform.nativeStorySave()).apply()
        } catch (_: Throwable) { }
    }
}
