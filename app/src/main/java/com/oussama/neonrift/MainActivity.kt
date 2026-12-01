package com.oussama.neonrift

import android.app.Activity
import android.os.Bundle
import android.view.View

class MainActivity : Activity() {
    private var gameView: NativeGameView? = null
    private var frontendView: NativeFrontendView? = null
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
            when (action) {
                1 -> prefs.edit().putBoolean("language_chosen", true).apply()
                2 -> startGame()
                3 -> finish()
            }
        }
        frontendView = view
        gameView = null
        setContentView(view)
    }

    private fun startGame() {
        val view = NativeGameView(this)
        gameView = view
        frontendView = null
        val arabic = (prefs.getString("language", "ar") ?: "ar") == "ar"
        setContentView(GameOverlay(this, view, arabic))
    }

    override fun onWindowFocusChanged(hasFocus: Boolean) {
        super.onWindowFocusChanged(hasFocus)
        if (hasFocus) applyImmersiveMode()
    }

    override fun onPause() {
        gameView?.onPause()
        super.onPause()
    }

    override fun onResume() {
        super.onResume()
        gameView?.onResume()
        applyImmersiveMode()
    }

    @Suppress("DEPRECATION")
    override fun onBackPressed() {
        if (gameView != null) {
            gameView?.onPause()
            showNativeFrontend()
        } else {
            super.onBackPressed()
        }
    }
}
