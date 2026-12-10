package com.oussama.neonrift

/**
 * JNI of the native sound engine (track E, cpp/audio). Safe to call at any time: if the library cannot be loaded every call
 * is a no-op and [active] is false, so [GameAudio] keeps playing the effects with SoundPool.
 */
object NativeAudio {
    private val loaded: Boolean = try {
        System.loadLibrary("neonrift")
        true
    } catch (e: UnsatisfiedLinkError) {
        false
    }

    @JvmStatic external fun nativeActive(): Boolean
    @JvmStatic external fun nativeSettings(on: Boolean, sfxVolume: Float)
    @JvmStatic external fun nativeCategoryVolume(cat: Int, v: Float)
    @JvmStatic external fun nativePause()
    @JvmStatic external fun nativeResume()
    @JvmStatic external fun nativeHold(hold: Boolean)
    @JvmStatic external fun nativeMusicPlay(name: String): Boolean
    @JvmStatic external fun nativeMusicSettings(on: Boolean, volume: Float)
    @JvmStatic external fun nativeMusicStop()
    @JvmStatic external fun nativePlaySfx(name: String): Boolean

    /** True when the native mixer has its sound bank and the output stream is running (it then plays the game effects). */
    fun active(): Boolean = loaded && try { nativeActive() } catch (e: UnsatisfiedLinkError) { false }

    /** E4: the native player takes the music track (menu_a / game_a / boss_a). False -> the caller plays it itself (MediaPlayer). */
    fun musicPlay(name: String): Boolean = loaded && try { nativeMusicPlay(name) } catch (e: UnsatisfiedLinkError) { false }

    /** UI sound by name ("click", "menu_open", "coin", ...). False when the native engine is not running (caller falls back). */
    fun sfx(name: String): Boolean = loaded && try { nativePlaySfx(name) } catch (e: UnsatisfiedLinkError) { false }

    /** settings "music" on/off and "musicVolume" 0..1. */
    fun musicSettings(on: Boolean, volume: Float) {
        if (loaded) try { nativeMusicSettings(on, volume) } catch (e: UnsatisfiedLinkError) { }
    }

    fun musicStop() {
        if (loaded) try { nativeMusicStop() } catch (e: UnsatisfiedLinkError) { }
    }

    /** state.audioOn and the effects volume 0..1. */
    fun settings(on: Boolean, sfxVolume: Float) {
        if (loaded) try { nativeSettings(on, sfxVolume) } catch (e: UnsatisfiedLinkError) { }
    }

    /** owner: separate volumes (0 player/weapons, 1 enemies, 2 companions, 3 interface), 0..1 */
    fun categoryVolume(cat: Int, v: Float) {
        if (loaded) try { nativeCategoryVolume(cat, v) } catch (e: UnsatisfiedLinkError) { }
    }

    fun pause() {
        if (loaded) try { nativePause() } catch (e: UnsatisfiedLinkError) { }
    }

    fun resume() {
        if (loaded) try { nativeResume() } catch (e: UnsatisfiedLinkError) { }
    }

    /** Ads (AdsBridge): true silences new sounds and pauses the stream while a full-screen ad is shown; false restores. */
    /** GameAudio registers here so the MediaPlayer music is muted during ads too (request 17). */
    @Volatile var onHold: ((Boolean) -> Unit)? = null
    fun hold(hold: Boolean) {
        onHold?.invoke(hold)
        if (loaded) try { nativeHold(hold) } catch (e: UnsatisfiedLinkError) { }
    }
}
