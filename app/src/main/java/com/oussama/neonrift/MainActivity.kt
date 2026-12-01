package com.oussama.neonrift

import android.app.Activity
import android.os.Bundle
import android.view.View

class MainActivity : Activity() {
    private var gameView: NativeGameView? = null
    private var frontendView: NativeFrontendView? = null
    private val audio by lazy { GameAudio(this) }
    private val prefs by lazy { getSharedPreferences("neon_rift", MODE_PRIVATE) }
    private val languageCodes = listOf("ar", "en", "es", "zh", "ja", "fr", "pt", "ru", "de", "id", "hi", "tr")

    @Suppress("DEPRECATION")
    private fun applyImmersiveMode() {
        window.decorView.systemUiVisibility = (
            View.SYSTEM_UI_FLAG_FULLSCREEN or View.SYSTEM_UI_FLAG_HIDE_NAVIGATION or
                View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY or View.SYSTEM_UI_FLAG_LAYOUT_STABLE or
                View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN or View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
            )
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        applyImmersiveMode()
        volumeControlStream = android.media.AudioManager.STREAM_MUSIC
        window.addFlags(android.view.WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        showNativeFrontend()
    }

    private fun showNativeFrontend() {
        val chosen = prefs.getBoolean("language_chosen", false)
        val code = prefs.getString("language", "ar") ?: "ar"
        val index = languageCodes.indexOf(code).let { if (it < 0) 0 else it }
        val view = NativeFrontendView(this, chosen, index) { action, selectedLanguage ->
            val safeIndex = selectedLanguage.coerceIn(0, languageCodes.lastIndex)
            prefs.edit().putString("language", languageCodes[safeIndex]).apply()
            if (action != 0) audio.click()
            when (action) {
                1 -> prefs.edit().putBoolean("language_chosen", true).apply()
                2 -> startGame()
                3 -> finish()
            }
        }
        frontendView = view
        gameView = null
        setContentView(view)
        audio.music("menu_a")
    }

    private fun startGame() {
        val view = NativeGameView(this)
        gameView = view
        frontendView = null
        val arabic = (prefs.getString("language", "ar") ?: "ar") == "ar"
        setContentView(GameOverlay(this, view, arabic, audio) {
            gameView?.onPause()
            gameView?.onEvents = null
            showNativeFrontend()
        })
    }

    override fun onWindowFocusChanged(hasFocus: Boolean) {
        super.onWindowFocusChanged(hasFocus)
        if (hasFocus) applyImmersiveMode()
    }

    override fun onPause() {
        gameView?.onPause()
        audio.pause()
        super.onPause()
    }

    override fun onResume() {
        super.onResume()
        gameView?.onResume()
        audio.resume()
        applyImmersiveMode()
    }

    override fun onDestroy() {
        audio.release()
        super.onDestroy()
    }

    @Suppress("DEPRECATION")
    override fun onBackPressed() {
        if (gameView != null) {
            gameView?.onPause()
            gameView?.onEvents = null
            showNativeFrontend()
        } else {
            super.onBackPressed()
        }
    }
}
