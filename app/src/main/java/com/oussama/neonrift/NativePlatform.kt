package com.oussama.neonrift

/** Platform JNI owned by track G (kept out of NativeGameView, which belongs to another track). */
object NativePlatform {
    init {
        System.loadLibrary("neonrift")
    }

    /** Story progress text from GameState.h (saveStory). */
    @JvmStatic external fun nativeStorySave(): String

    /** Loads text produced by [nativeStorySave]; false when invalid (state stays at defaults). */
    @JvmStatic external fun nativeStoryLoad(text: String): Boolean
}
