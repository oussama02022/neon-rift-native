package com.oussama.neonrift

import android.app.Activity
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.graphics.Color
import android.graphics.Typeface
import android.graphics.drawable.GradientDrawable
import android.view.Gravity
import android.view.View
import android.view.ViewGroup
import android.widget.Button
import android.widget.FrameLayout
import android.widget.LinearLayout
import android.widget.ProgressBar
import android.widget.ScrollView
import android.widget.TextView

class MainActivity : Activity() {
    private var gameView: NativeGameView? = null
    private val handler = Handler(Looper.getMainLooper())
    private val prefs by lazy { getSharedPreferences("neon_rift", MODE_PRIVATE) }
    private var selectedLanguage = "ar"
    private val cyan = Color.rgb(82, 247, 255)
    private val purple = Color.rgb(167, 139, 250)
    private val background = Color.rgb(5, 9, 20)

    private data class Language(val code: String, val name: String, val flag: String)
    private val languages = listOf(
        Language("ar", "العربية", "🇩🇿"), Language("en", "English", "🇬🇧"),
        Language("es", "Español", "🇪🇸"), Language("zh", "中文", "🇨🇳"),
        Language("ja", "日本語", "🇯🇵"), Language("fr", "Français", "🇫🇷"),
        Language("pt", "Português", "🇵🇹"), Language("ru", "Русский", "🇷🇺"),
        Language("de", "Deutsch", "🇩🇪"), Language("id", "Indonesia", "🇮🇩"),
        Language("hi", "हिन्दी", "🇮🇳"), Language("tr", "Türkçe", "🇹🇷")
    )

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
        selectedLanguage = prefs.getString("language", "ar") ?: "ar"
        showLoading()
    }

    private fun dp(value: Int): Int = (value * resources.displayMetrics.density).toInt()

    private fun panelBackground(stroke: Int = Color.rgb(35, 55, 78), fill: Int = Color.rgb(10, 18, 36)): GradientDrawable =
        GradientDrawable().apply {
            shape = GradientDrawable.RECTANGLE
            cornerRadius = dp(16).toFloat()
            setColor(fill)
            setStroke(dp(1), stroke)
        }

    private fun text(value: String, size: Float, color: Int, bold: Boolean = false): TextView =
        TextView(this).apply {
            text = value
            textSize = size
            setTextColor(color)
            gravity = Gravity.CENTER
            if (bold) typeface = Typeface.create("sans-serif-black", Typeface.BOLD)
        }

    private fun baseScreen(): LinearLayout {
        return LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            gravity = Gravity.CENTER
            setPadding(dp(24), dp(24), dp(24), dp(24))
            setBackgroundColor(this@MainActivity.background)
            layoutParams = FrameLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT
            )
        }
    }

    private fun addBrand(parent: LinearLayout, small: Boolean = false) {
        val brand = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            gravity = Gravity.CENTER
        }
        brand.addView(text("◉", if (small) 48f else 64f, cyan, true))
        val title = LinearLayout(this).apply { orientation = LinearLayout.HORIZONTAL; gravity = Gravity.CENTER }
        title.addView(text("NEON", if (small) 30f else 38f, cyan, true))
        title.addView(text(" RIFT", if (small) 30f else 38f, purple, true))
        brand.addView(title)
        brand.addView(text("A R E N A   R O G U E L I T E", 10f, Color.LTGRAY, true))
        parent.addView(brand)
    }

    private fun showLoading() {
        // Native recreation of the original loading composition (index.html + main-ui.css + loading.js).
        val loading = NativeLoadingView(this)
        setContentView(loading)

        // This stage completes Android's native screen setup; later asset/system
        // initialization will report its own real progress through setProgress().
        handler.postDelayed({
            loading.setProgress(100)
            handler.postDelayed({
                if (prefs.getBoolean("language_chosen", false)) showMainMenu()
                else showLanguageSelection()
            }, 550)
        }, 350)
    }

    private fun showLanguageSelection() {
        // Portrait: brand, grid, confirm stacked. Wide: brand + confirm left, grid right.
        val wide = resources.displayMetrics.widthPixels > resources.displayMetrics.heightPixels
        val screen = baseScreen().apply { orientation = if (wide) LinearLayout.HORIZONTAL else LinearLayout.VERTICAL }
        val side = LinearLayout(this).apply { orientation = LinearLayout.VERTICAL; gravity = Gravity.CENTER }
        addBrand(side, true)
        side.addView(text("SELECT LANGUAGE", 16f, Color.WHITE, true), LinearLayout.LayoutParams(-1, dp(36)).apply { topMargin = dp(10) })
        side.addView(text("يمكنك تغيير اللغة لاحقاً من الإعدادات", 11f, Color.LTGRAY), LinearLayout.LayoutParams(-1, dp(30)))
        val confirm = Button(this).apply {
            text = if (selectedLanguage == "ar") "متابعة  ✓" else "Continue  ✓"
            textSize = 15f
            isAllCaps = false
            setTextColor(Color.rgb(4, 14, 25))
            background = GradientDrawable(GradientDrawable.Orientation.LEFT_RIGHT, intArrayOf(cyan, purple)).apply { cornerRadius = dp(14).toFloat() }
            setOnClickListener {
                prefs.edit().putString("language", selectedLanguage).putBoolean("language_chosen", true).apply()
                showMainMenu()
            }
        }
        side.addView(confirm, LinearLayout.LayoutParams(-1, dp(48)).apply { topMargin = dp(12) })
        val grid = android.widget.GridLayout(this).apply { columnCount = if (wide) 3 else 2 }
        languages.forEach { lang ->
            val selected = selectedLanguage == lang.code
            val button = Button(this).apply {
                text = "${lang.flag}  ${lang.name}"
                textSize = 13f
                isAllCaps = false
                setTextColor(if (selected) cyan else Color.WHITE)
                background = panelBackground(if (selected) cyan else Color.rgb(35, 55, 78))
                setOnClickListener { selectedLanguage = lang.code; showLanguageSelection() }
            }
            val params = android.widget.GridLayout.LayoutParams().apply {
                width = 0; height = dp(46)
                columnSpec = android.widget.GridLayout.spec(android.widget.GridLayout.UNDEFINED, 1f)
                setMargins(dp(4), dp(4), dp(4), dp(4))
            }
            grid.addView(button, params)
        }
        val scroll = ScrollView(this).apply { addView(grid) }
        if (wide) {
            screen.addView(side, LinearLayout.LayoutParams(0, -1, 1f))
            screen.addView(scroll, LinearLayout.LayoutParams(0, -1, 1.5f).apply { leftMargin = dp(16) })
        } else {
            val confirmView = side.getChildAt(side.childCount - 1)
            side.removeView(confirmView)
            screen.addView(side, LinearLayout.LayoutParams(-1, -2))
            screen.addView(scroll, LinearLayout.LayoutParams(-1, 0, 1f).apply { topMargin = dp(10); bottomMargin = dp(10) })
            screen.addView(confirmView, LinearLayout.LayoutParams(-1, dp(54)))
        }
        setContentView(screen)
    }

    private fun showMainMenu() {
        // Native recreation of the original #menu (see NativeMenuView).
        val ar = selectedLanguage == "ar"
        setContentView(NativeMenuView(this, selectedLanguage, prefs.getInt("best_wave", 1), prefs.getInt("shards", 0)) { action ->
            when (action) {
                NativeMenuView.Action.ENDLESS -> startGame()
                NativeMenuView.Action.SETTINGS -> showLanguageSelectionFromMenu()
                NativeMenuView.Action.EXIT -> finish()
                else -> android.widget.Toast.makeText(this, if (ar) "قريباً" else "Coming soon", android.widget.Toast.LENGTH_SHORT).show()
            }
        })
    }

    private fun showLanguageSelectionFromMenu() {
        showLanguageSelection()
    }

    private var root: FrameLayout? = null
    private var hudText: TextView? = null
    private var audio: GameAudio? = null
    private var levelUpOverlay: View? = null
    private var gameOverOverlay: View? = null
    private val hudTick = object : Runnable {
        override fun run() {
            val view = gameView ?: return
            val bits = view.sfx()
            audio?.events(bits and 0xFF)
            audio?.music(if (bits and 256 != 0) "boss_a" else "game_a")
            val s = view.stats()
            if (s.size >= 9) {
                val ar = selectedLanguage == "ar"
                hudText?.text = if (ar) "المستوى ${s[0].toInt()}   •   الموجة ${s[3].toInt()}" else "LV ${s[0].toInt()}   •   WAVE ${s[3].toInt()}"
                if (s[3].toInt() > prefs.getInt("best_wave", 1)) prefs.edit().putInt("best_wave", s[3].toInt()).apply()
                if (s[7] > 0.5f && gameOverOverlay == null) showGameOver(view, s)
                else if (s[6] > 0.5f && levelUpOverlay == null && gameOverOverlay == null) {
                    val c = view.choices()
                    if (c.isNotEmpty()) showLevelUp(view, c, s[0].toInt())
                }
            }
            handler.postDelayed(this, 60)
        }
    }

    private fun startGame() {
        if (audio == null) audio = GameAudio(this)
        val view = NativeGameView(this)
        gameView = view
        val frame = FrameLayout(this)
        frame.addView(view, FrameLayout.LayoutParams(-1, -1))
        val hud = text("", 12f, Color.WHITE, true).apply { gravity = Gravity.END }
        frame.addView(hud, FrameLayout.LayoutParams(-2, -2, Gravity.TOP or Gravity.END).apply { topMargin = dp(10); rightMargin = dp(14) })
        hudText = hud
        root = frame
        setContentView(frame)
        handler.post(hudTick)
    }

    private fun stopGame() {
        handler.removeCallbacks(hudTick)
        levelUpOverlay = null
        gameOverOverlay = null
        hudText = null
        root = null
        gameView?.onPause()
        gameView = null
        audio?.music("menu_a")
    }

    private fun showGameOver(view: NativeGameView, s: FloatArray) {
        val ar = selectedLanguage == "ar"
        val overlay = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            gravity = Gravity.CENTER
            setBackgroundColor(Color.argb(225, 12, 3, 8))
            isClickable = true
        }
        overlay.addView(text(if (ar) "انتهت اللعبة" else "GAME OVER", 30f, Color.rgb(255, 77, 109), true), LinearLayout.LayoutParams(-1, -2))
        val stats = if (ar) "الموجة ${s[3].toInt()}   •   المستوى ${s[0].toInt()}   •   القتلى ${s[8].toInt()}"
                    else "WAVE ${s[3].toInt()}   •   LV ${s[0].toInt()}   •   KILLS ${s[8].toInt()}"
        overlay.addView(text(stats, 15f, Color.WHITE, true), LinearLayout.LayoutParams(-1, dp(56)))
        val retry = Button(this).apply {
            text = if (ar) "إعادة المحاولة" else "TRY AGAIN"
            isAllCaps = false
            textSize = 16f
            setTextColor(Color.rgb(4, 14, 25))
            background = GradientDrawable(GradientDrawable.Orientation.LEFT_RIGHT, intArrayOf(cyan, purple)).apply { cornerRadius = dp(14).toFloat() }
            setOnClickListener {
                view.restart()
                root?.removeView(overlay)
                gameOverOverlay = null
            }
        }
        overlay.addView(retry, LinearLayout.LayoutParams(dp(260), dp(52)))
        val menu = Button(this).apply {
            text = if (ar) "القائمة الرئيسية" else "MAIN MENU"
            isAllCaps = false
            setTextColor(Color.WHITE)
            background = panelBackground()
            setOnClickListener { stopGame(); showMainMenu() }
        }
        overlay.addView(menu, LinearLayout.LayoutParams(dp(260), dp(46)).apply { topMargin = dp(10) })
        gameOverOverlay = overlay
        root?.addView(overlay, FrameLayout.LayoutParams(-1, -1))
    }

    private fun showLevelUp(view: NativeGameView, choices: IntArray, level: Int) {
        val ar = selectedLanguage == "ar"
        val overlay = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            gravity = Gravity.CENTER
            setBackgroundColor(Color.argb(205, 3, 6, 14))
            setPadding(dp(16), dp(12), dp(16), dp(12))
            isClickable = true
        }
        overlay.addView(text(if (ar) "ترقية المستوى $level" else "LEVEL UP  •  LV $level", 22f, cyan, true), LinearLayout.LayoutParams(-1, -2))
        overlay.addView(text(if (ar) "اختر ترقية" else "Choose an upgrade", 12f, Color.LTGRAY), LinearLayout.LayoutParams(-1, dp(30)))
        val row = LinearLayout(this).apply { orientation = LinearLayout.HORIZONTAL; gravity = Gravity.CENTER }
        for (i in 0 until choices.size / 2) {
            val info = UpgradeStrings.list.getOrNull(choices[i * 2]) ?: continue
            val lvl = choices[i * 2 + 1]
            val card = LinearLayout(this).apply {
                orientation = LinearLayout.VERTICAL
                gravity = Gravity.CENTER
                background = panelBackground(cyan, Color.rgb(10, 18, 36))
                setPadding(dp(10), dp(12), dp(10), dp(12))
                setOnClickListener {
                    view.pick(i)
                    root?.removeView(overlay)
                    levelUpOverlay = null
                }
            }
            card.addView(text(info.icon, 34f, Color.WHITE))
            card.addView(text(info.name, 14f, cyan, true), LinearLayout.LayoutParams(-1, -2).apply { topMargin = dp(4) })
            card.addView(text(if (ar) info.ar else info.en, 11f, Color.LTGRAY), LinearLayout.LayoutParams(-1, -2).apply { topMargin = dp(6) })
            card.addView(text("${lvl} → ${lvl + 1} / ${info.max}", 11f, purple, true), LinearLayout.LayoutParams(-1, -2).apply { topMargin = dp(8) })
            row.addView(card, LinearLayout.LayoutParams(0, -2, 1f).apply { setMargins(dp(6), 0, dp(6), 0) })
        }
        overlay.addView(row, LinearLayout.LayoutParams(-1, -2))
        levelUpOverlay = overlay
        root?.addView(overlay, FrameLayout.LayoutParams(-1, -1))
    }

    override fun onWindowFocusChanged(hasFocus: Boolean) {
        super.onWindowFocusChanged(hasFocus)
        if (hasFocus) applyImmersiveMode()
    }

    override fun onPause() {
        audio?.pause()
        gameView?.onPause()
        super.onPause()
    }

    override fun onResume() {
        super.onResume()
        gameView?.onResume()
        audio?.resume()
        applyImmersiveMode()
    }

    override fun onBackPressed() {
        if (gameView != null) {
            stopGame()
            showMainMenu()
        } else {
            super.onBackPressed()
        }
    }
}
