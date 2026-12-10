package com.oussama.neonrift

import android.content.Context
import android.media.AudioAttributes
import android.media.AudioFocusRequest
import android.media.AudioManager
import android.media.MediaPlayer
import android.media.SoundPool
import android.os.SystemClock

/** Music and effects taken from the original game. All calls must come from the UI thread. */
class GameAudio(private val context: Context) {
    private val attributes = AudioAttributes.Builder()
        .setUsage(AudioAttributes.USAGE_GAME)
        .setContentType(AudioAttributes.CONTENT_TYPE_SONIFICATION)
        .build()
    private val pool = SoundPool.Builder().setMaxStreams(8).setAudioAttributes(attributes).build()

    // Order matches the bits of nr::Event.
    private val names = listOf("shoot", "hit", "enemy_die", "xp", "level", "player_hurt", "boss_spawn", "boss_die", "click", "weapon_swap")
    private val minGapMs = longArrayOf(70, 60, 50, 40, 200, 150, 500, 500, 50, 100)
    private val lastPlayed = LongArray(names.size)
    private val sounds = names.map { name ->
        context.assets.openFd("sfx/$name.ogg").use { pool.load(it, 1) }
    }
    private var player: MediaPlayer? = null
    private var soundOn = true
    private var musicOn = true
    private var sfxVol = .9f
    private var musicVol = .35f
    private var track = ""
    private var resumed = true

    // E6: audio focus. A call / another media app takes focus -> everything pauses; it returns -> resume (only while the app is in front).
    private val am = context.getSystemService(Context.AUDIO_SERVICE) as AudioManager
    private var focusLost = false
    /** set by the activity: audio focus taken away (call / other media app). */
    var onInterrupt: (() -> Unit)? = null
    private val focusListener = AudioManager.OnAudioFocusChangeListener { change ->
        when (change) {
            AudioManager.AUDIOFOCUS_LOSS_TRANSIENT_CAN_DUCK, AudioManager.AUDIOFOCUS_LOSS_TRANSIENT -> { /* owner: notifications / short sounds never pause the game or the music */ }
            AudioManager.AUDIOFOCUS_LOSS -> {
                focusLost = true
                player?.pause(); pool.autoPause(); NativeAudio.pause()
                onInterrupt?.invoke()  // settings.js onAudioInterruption: another media app took over for good -> the game auto-pauses
            }
            AudioManager.AUDIOFOCUS_GAIN -> if (focusLost) {
                focusLost = false
                if (resumed) { if (musicOn) player?.start(); pool.autoResume(); NativeAudio.resume() }
            }
        }
    }
    private val focusRequest: AudioFocusRequest? =
        if (android.os.Build.VERSION.SDK_INT >= 26)
            AudioFocusRequest.Builder(AudioManager.AUDIOFOCUS_GAIN)
                .setAudioAttributes(AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_GAME).setContentType(AudioAttributes.CONTENT_TYPE_MUSIC).build())
                .setOnAudioFocusChangeListener(focusListener).build()
        else null

    @Suppress("DEPRECATION")
    private fun requestFocus() {
        try {
            if (focusRequest != null) am.requestAudioFocus(focusRequest)
            else am.requestAudioFocus(focusListener, AudioManager.STREAM_MUSIC, AudioManager.AUDIOFOCUS_GAIN)
        } catch (e: Exception) { }
    }

    @Suppress("DEPRECATION")
    private fun abandonFocus() {
        try {
            if (focusRequest != null) am.abandonAudioFocusRequest(focusRequest) else am.abandonAudioFocus(focusListener)
        } catch (e: Exception) { }
    }

    private fun play(index: Int) {
        val now = SystemClock.uptimeMillis()
        if (!resumed || !soundOn || now - lastPlayed[index] < minGapMs[index]) return
        lastPlayed[index] = now
        pool.play(sounds[index], sfxVol, sfxVol, 1, 0, 1f)
    }

    fun events(bits: Int) {
        // The native mixer (audio/*) plays the game effects once its bank is loaded; SoundPool stays as the fallback
        // for devices where the native output stream could not start (API 24-25).
        if (NativeAudio.active()) return
        for (i in 0 until 8) if (bits and (1 shl i) != 0) play(i)
    }
    /** UI sound by original name; native mixer first, SoundPool click as the fallback for the generic ones. */
    fun ui(name: String) {
        if (NativeAudio.sfx(name)) return
        if (name == "click" || name == "menu_open" || name == "menu_close") play(8)
    }
    fun click() = ui("click")
    fun weaponSwap() = play(9)

    /** "menu_a", "game_a" or "boss_a"; keeps playing if that track is already active. */
    fun music(base: String) {
        val name = base + MusicStyle.suffix(context)  // music.js fileKey(): classic = the original file, otherwise "<id>_calm|_rhythm"
        if (name == track) return
        track = name
        player?.release(); player = null
        if (NativeAudio.musicPlay(name)) return  // E4: the native player cross-fades it (and resumes the play track after the boss)
        player = MediaPlayer().apply {
            setAudioAttributes(AudioAttributes.Builder()
                .setUsage(AudioAttributes.USAGE_GAME)
                .setContentType(AudioAttributes.CONTENT_TYPE_MUSIC)
                .build())
            context.assets.openFd("music/$name.ogg").use { setDataSource(it.fileDescriptor, it.startOffset, it.length) }
            isLooping = true
            if (adHold) setVolume(0f, 0f) else setVolume(musicVol, musicVol)
            prepare()
            if (resumed && musicOn) start()
        }
    }

    /** Applies the settings-panel values (SettingsStore) immediately. */
    fun applySettings() {
        soundOn = SettingsStore.bool(context, "sound")
        musicOn = SettingsStore.bool(context, "music")
        sfxVol = SettingsStore.int(context, "sfxVolume") / 100f
        musicVol = SettingsStore.int(context, "musicVolume") / 100f
        val cur = track
        if (cur.isNotEmpty()) {  // musicSetStyle: applied immediately (classic = no suffix, so compare whole names)
            val base = cur.removeSuffix("_calm").removeSuffix("_rhythm")
            if (base + MusicStyle.suffix(context) != cur) { track = ""; music(base) }
        }
        NativeAudio.settings(soundOn, sfxVol)
        for ((i, k) in listOf("sfxPlayerVolume", "sfxEnemyVolume", "sfxCompanionVolume", "sfxUiVolume").withIndex()) NativeAudio.categoryVolume(i, SettingsStore.int(context, k) / 100f)
        NativeAudio.musicSettings(musicOn, musicVol)
        player?.let {
            if (adHold) it.setVolume(0f, 0f) else it.setVolume(musicVol, musicVol)
            if (!musicOn && it.isPlaying) it.pause() else if (musicOn && resumed && !it.isPlaying) it.start()
        }
    }

    private var adHold = false
    init { NativeAudio.onHold = { h -> adHold = h; player?.let { p -> if (h) p.setVolume(0f, 0f) else p.setVolume(musicVol, musicVol) } } }

    fun pause() {
        resumed = false
        abandonFocus()
        player?.pause()
        pool.autoPause()
        NativeAudio.pause()
    }

    fun resume() {
        resumed = true
        focusLost = false
        requestFocus()
        if (musicOn) player?.start()
        pool.autoResume()
        NativeAudio.resume()
    }

    fun release() {
        abandonFocus()
        if (NativeAudio.onHold != null) NativeAudio.onHold = null
        NativeAudio.musicStop()
        player?.release()
        player = null
        pool.release()
    }
}
