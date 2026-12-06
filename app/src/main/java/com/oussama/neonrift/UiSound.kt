package com.oussama.neonrift

/** UI sounds of the original (sfx('click'), 'menu_open', 'menu_close', 'coin', 'unlock', 'error', 'achievement'). Native mixer only. */
object UiSound {
    fun click() { NativeAudio.sfx("click") }
    fun open() { NativeAudio.sfx("menu_open") }
    fun close() { NativeAudio.sfx("menu_close") }
    fun coin() { NativeAudio.sfx("coin") }
    fun unlock() { NativeAudio.sfx("unlock") }
    fun error() { NativeAudio.sfx("error") }
    fun sfxName(n: String) { NativeAudio.sfx(n) }
    fun achievement() { NativeAudio.sfx("achievement") }
}

/** Closing a screen from a tap: menu_close, then the original action. */
fun UiSound.closeThen(f: () -> Unit) { close(); f() }
