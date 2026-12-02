package com.oussama.neonrift

import android.content.Context
import android.graphics.Color
import android.graphics.drawable.GradientDrawable
import android.view.Gravity
import android.view.View
import android.widget.Button
import android.widget.FrameLayout
import android.widget.LinearLayout
import android.widget.TextView

/** Native Android controls above the game: weapon switch and level-up choices (Arabic or English). */
class GameOverlay(
    context: Context,
    private val game: NativeGameView,
    private val arabic: Boolean,
    private val audio: GameAudio,
    private val onMenu: () -> Unit
) : FrameLayout(context) {
    // Order matches nr::Upgrade and the weapons table in game_data.h.
    private val upgrades = if (arabic) listOf(
        "سرعة الإطلاق", "الضرر +20%", "سرعة الحركة +10%", "أقصى صحة +15", "مقذوف إضافي",
        "مدى الالتقاط +50%", "فرصة الضربة الحرجة", "ضرر الضربة الحرجة", "رصاص أكبر",
        "مدة القدرات المؤقتة +10ث", "مؤقت: اختراق الرصاص", "مؤقت: امتصاص الحياة", "مؤقت: رصاص متفجر",
        "مؤقت: رصاص موجّه", "مؤقت: تجديد الصحة", "مؤقت: خبرة إضافية"
    ) else listOf(
        "Fire rate", "Damage +20%", "Move speed +10%", "Max HP +15", "Extra projectile",
        "Pickup range +50%", "Crit chance", "Crit damage", "Heavy rounds",
        "Temp powers +10s", "Temp: pierce", "Temp: lifesteal", "Temp: explosive rounds",
        "Temp: homing rounds", "Temp: regeneration", "Temp: bonus XP"
    )
    private val weapons = if (arabic) listOf(
        "الشوزن", "الرشاش", "اللهب", "الريلغن", "التجميد", "الصاروخ",
        "القرص الارتدادي", "الصاعقة المتسلسلة", "سرب الصواريخ", "القنبلة العنقودية", "القناص", "مدفع الصدع"
    ) else listOf(
        "Shotgun", "SMG", "Flamethrower", "Railgun", "Cryo Blaster", "Rocket",
        "Ricochet Disc", "Chain", "Missile Swarm", "Grenade", "Sniper", "Rift Cannon"
    )
    private val pistol = if (arabic) "المسدس" else "Pistol"
    private val hud = HudView(context, arabic)
    private val switchButton = Button(context)
    private val dashButton = Button(context)
    private val pauseButton = Button(context)
    private val pausePanel = LinearLayout(context)
    private val overPanel = LinearLayout(context)
    private var overShown = false
    private val panel = LinearLayout(context)
    private var shownChoice = ""

    private fun dp(v: Int) = (v * resources.displayMetrics.density).toInt()
    private fun box() = GradientDrawable().apply {
        cornerRadius = dp(14).toFloat()
        setColor(Color.rgb(10, 18, 38))
        setStroke(dp(1), Color.rgb(82, 247, 255))
    }
    private fun button(button: Button) = button.apply {
        isAllCaps = false
        setTextColor(Color.WHITE)
        background = box()
    }

    init {
        addView(game)
        addView(hud, LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.MATCH_PARENT))
        button(switchButton).setOnClickListener {
            audio.weaponSwap()
            game.switchWeapon()
        }
        switchButton.visibility = View.GONE
        addView(switchButton, LayoutParams(dp(150), dp(64), Gravity.BOTTOM or Gravity.RIGHT).apply {
            rightMargin = dp(16); bottomMargin = dp(150)
        })
        // Dash button sits where the original has it: a little right of centre, low on the screen.
        val screenDp = resources.displayMetrics.widthPixels / resources.displayMetrics.density
        button(dashButton).apply {
            text = "»"
            textSize = 26f
            setTextColor(Color.rgb(82, 247, 255))
            background = GradientDrawable().apply {
                shape = GradientDrawable.OVAL
                setColor(Color.argb(150, 8, 28, 40))
                setStroke(dp(3), Color.rgb(82, 247, 255))
            }
            setOnClickListener { audio.weaponSwap(); game.dash() }
        }
        addView(dashButton, LayoutParams(dp(56), dp(56), Gravity.BOTTOM or Gravity.RIGHT).apply {
            rightMargin = dp((screenDp * .41f - 28f).toInt().coerceAtLeast(8)); bottomMargin = dp(52)
        })
        button(pauseButton).apply {
            text = "II"
            setTextColor(Color.rgb(82, 247, 255))
            setPadding(0, 0, 0, 0)
            setOnClickListener { audio.click(); setPaused(true) }
        }
        addView(pauseButton, LayoutParams(dp(44), dp(44), Gravity.TOP or Gravity.LEFT).apply { leftMargin = dp(6); topMargin = dp(36) })
        pausePanel.orientation = LinearLayout.VERTICAL
        pausePanel.gravity = Gravity.CENTER
        pausePanel.setPadding(dp(32), dp(32), dp(32), dp(32))
        pausePanel.setBackgroundColor(Color.argb(225, 5, 8, 15))
        pausePanel.isClickable = true
        pausePanel.visibility = View.GONE
        overPanel.orientation = LinearLayout.VERTICAL
        overPanel.gravity = Gravity.CENTER
        overPanel.setPadding(dp(32), dp(32), dp(32), dp(32))
        overPanel.setBackgroundColor(Color.argb(230, 5, 8, 15))
        overPanel.isClickable = true
        overPanel.visibility = View.GONE
        panel.orientation = LinearLayout.VERTICAL
        panel.gravity = Gravity.CENTER
        panel.setPadding(dp(32), dp(32), dp(32), dp(32))
        panel.setBackgroundColor(Color.argb(215, 5, 8, 15))
        panel.isClickable = true
        panel.visibility = View.GONE
        addView(panel, LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.MATCH_PARENT))
        addView(overPanel, LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.MATCH_PARENT))
        addView(pausePanel, LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.MATCH_PARENT))
        game.onState = { update(it) }
        audio.music("game_a")
        game.onEvents = { bits ->
            audio.events(bits)
            audio.music(if (bits and 256 != 0) "boss_a" else "game_a")
        }
    }

    private fun setPaused(on: Boolean) {
        game.pause(on)
        pausePanel.removeAllViews()
        pausePanel.visibility = if (on) View.VISIBLE else View.GONE
        if (!on) return
        val title = TextView(context).apply {
            text = if (arabic) "متوقف مؤقتاً" else "PAUSED"
            textSize = 28f; setTextColor(Color.rgb(82, 247, 255)); gravity = Gravity.CENTER
        }
        pausePanel.addView(title, LinearLayout.LayoutParams(-1, -2).apply { bottomMargin = dp(28) })
        val resume = button(Button(context)).apply {
            text = if (arabic) "متابعة" else "Resume"; textSize = 18f
            setOnClickListener { audio.click(); setPaused(false) }
        }
        val menu = button(Button(context)).apply {
            text = if (arabic) "القائمة" else "Menu"; textSize = 18f
            setOnClickListener { audio.click(); onMenu() }
        }
        pausePanel.addView(resume, LinearLayout.LayoutParams(-1, dp(60)))
        pausePanel.addView(menu, LinearLayout.LayoutParams(-1, dp(60)).apply { topMargin = dp(12) })
    }

    private fun showGameOver(s: IntArray) {
        overShown = true
        overPanel.removeAllViews()
        overPanel.visibility = View.VISIBLE
        fun label(text: String, size: Float, color: Int) = TextView(context).apply {
            this.text = text; textSize = size; setTextColor(color); gravity = Gravity.CENTER
        }
        overPanel.addView(label(if (arabic) "انهار الصدع" else "RIFT COLLAPSED", 28f, Color.rgb(255, 70, 110)),
            LinearLayout.LayoutParams(-1, -2).apply { bottomMargin = dp(24) })
        val time = "%d:%02d".format(s[20] / 60, s[20] % 60)
        val rows = if (arabic) listOf("القتلى" to s[19], "الموجة" to s[11], "المستوى" to s[8]) else listOf("Kills" to s[19], "Wave" to s[11], "Level" to s[8])
        for ((name, value) in rows) overPanel.addView(label("$name   $value", 20f, Color.WHITE), LinearLayout.LayoutParams(-1, -2).apply { topMargin = dp(8) })
        overPanel.addView(label((if (arabic) "الوقت   " else "Time   ") + time, 20f, Color.rgb(255, 205, 90)), LinearLayout.LayoutParams(-1, -2).apply { topMargin = dp(8) })
        fun action(text: String, run: () -> Unit) = button(Button(context)).apply {
            this.text = text; textSize = 18f
            isEnabled = false
            postDelayed({ isEnabled = true }, 600)
            setOnClickListener { audio.click(); run() }
        }
        overPanel.addView(action(if (arabic) "حاول مجدداً" else "Try Again") { overPanel.visibility = View.GONE; overShown = false; shownChoice = ""; game.restart() },
            LinearLayout.LayoutParams(-1, dp(60)).apply { topMargin = dp(28) })
        overPanel.addView(action(if (arabic) "القائمة" else "Menu") { onMenu() },
            LinearLayout.LayoutParams(-1, dp(60)).apply { topMargin = dp(12) })
    }

    private fun update(s: IntArray) {
        hud.set(s)
        if (s.size >= 21) {
            dashButton.text = if (s[18] > 0) "${s[18]}" else "»"
            dashButton.alpha = if (s[18] > 0) .55f else 1f
            if (s[17] == 1 && !overShown) showGameOver(s) else if (s[17] == 0 && overShown) {
                overShown = false
                overPanel.visibility = View.GONE
            }
            if (s[17] == 1) return
        }
        val kind = s[0]
        val weapon = s[4]
        switchButton.visibility = if (weapon >= 0) View.VISIBLE else View.GONE
        if (weapon >= 0) {
            val name = if (s[5] == 1) weapons[weapon] else pistol
            switchButton.text = "$name\n${weapons[weapon]}: ${s[6]}" + if (s[7] == 1) " ⏳" else ""
        }
        val key = if (kind == 0) "" else "$kind:${s[1]},${s[2]},${s[3]}:${s[8]}"
        if (key == shownChoice) return
        shownChoice = key
        panel.removeAllViews()
        panel.visibility = if (kind == 0) View.GONE else View.VISIBLE
        if (kind == 0) return
        val title = TextView(context).apply {
            text = if (kind == 2) { if (arabic) "اختر سلاحاً ثانوياً" else "Choose a secondary weapon" }
                   else { if (arabic) "ارتفع المستوى! اختر ترقية" else "Level up! Choose an upgrade" }
            textSize = 20f
            setTextColor(Color.rgb(82, 247, 255))
            gravity = Gravity.CENTER
        }
        panel.addView(title, LinearLayout.LayoutParams(-1, -2).apply { bottomMargin = dp(20) })
        for (i in 0 until 3) {
            val id = s[1 + i]
            if (id < 0) continue
            val choice = button(Button(context))
            choice.text = if (kind == 2) weapons[id] else upgrades[id]
            choice.textSize = 17f
            // A short delay stops a finger already on the screen from picking by accident.
            choice.isEnabled = false
            choice.postDelayed({ choice.isEnabled = true }, 400)
            choice.setOnClickListener {
                panel.visibility = View.GONE
                audio.click()
                game.choose(i)
            }
            panel.addView(choice, LinearLayout.LayoutParams(-1, dp(68)).apply { topMargin = dp(10) })
        }
    }
}
