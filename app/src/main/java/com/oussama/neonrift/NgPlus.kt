package com.oussama.neonrift

import android.content.Context
import android.graphics.Color
import android.graphics.drawable.GradientDrawable
import android.view.Gravity
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.TextView
import android.widget.Toast

/** systems/ngplus.js: one NG+ level (500 shards to enter, +2000 shards and the spectral skin as reward). Prefs "neon_ngplus". */
object NgPlus {
    const val COST = 500
    private fun p(c: Context) = c.getSharedPreferences("neon_ngplus", Context.MODE_PRIVATE)
    fun current(c: Context) = p(c).getInt("ngPlus", 0)
    fun unlocked(c: Context) = p(c).getInt("ngPlusUnlocked", 0)
    /** getNGPlusMultipliers(1).shards; applies to story rewards only. */
    fun shardMul(c: Context) = if (current(c) > 0) 1.5 else 1.0

    /** ngPlusOnStoryComplete: all 200 levels done unlocks NG+ once. True when newly unlocked. */
    fun onStoryComplete(c: Context): Boolean {
        if (StoryStore.stars(c, 200) <= 0 || unlocked(c) >= 1) return false
        p(c).edit().putInt("ngPlusUnlocked", 1).apply()
        return true
    }

    fun deactivate(c: Context) { p(c).edit().putInt("ngPlus", 0).apply() }

    /** ngPlusActivate(1): spends 500 shards, grants 2000 shards + the spectral skin. Null on success, else the i18n key of the error. */
    fun activate(c: Context): String? {
        if (unlocked(c) < 1) return "ng_locked_hint"
        if (current(c) == 1) return "ng_active"
        if (MetaStore.shards(c) < COST) return "ng_not_enough"
        MetaStore.addShards(c, -COST)
        p(c).edit().putInt("ngPlus", 1).putInt("ngPlusUnlocked", 1).apply()
        MetaStore.addShards(c, 2000)
        c.getSharedPreferences("neon_meta", Context.MODE_PRIVATE).edit().putBoolean("skin_spectral", true).apply()
        return null
    }
}

/** ngPlusUI.js: the NG+ panel (normal / NG+1 cards). */
class NgPlusView(context: Context, private val lang: String, private val onClose: () -> Unit, private val onEnter: () -> Unit) : LinearLayout(context) {
    private val d = resources.displayMetrics.density
    private fun dp(v: Int) = (v * d).toInt()
    private fun s(k: String) = NgStrings.t(lang, k)
    private val list = LinearLayout(context).apply { orientation = VERTICAL }
    private val shardsTv = tv("", 14f, Color.rgb(255, 209, 102), true)

    private fun tv(t: String, size: Float, col: Int, bold: Boolean = false) = TextView(context).apply {
        text = t; textSize = size; setTextColor(col); gravity = Gravity.CENTER
        if (bold) typeface = android.graphics.Typeface.DEFAULT_BOLD
    }
    private fun box(stroke: Int) = GradientDrawable().apply { setColor(Color.argb(220, 10, 18, 36)); setStroke(dp(1), stroke); cornerRadius = dp(14).toFloat() }

    init {
        orientation = VERTICAL
        setBackgroundColor(Color.argb(255, 4, 6, 14))
        setPadding(dp(16), dp(24), dp(16), dp(16))
        layoutDirection = if (lang == "ar") LAYOUT_DIRECTION_RTL else LAYOUT_DIRECTION_LTR
        addView(tv("🌟 " + s("ng_title"), 22f, Color.rgb(255, 209, 102), true))
        addView(tv(s("ng_sub"), 12f, Color.rgb(122, 136, 165)), LayoutParams(-1, -2).apply { topMargin = dp(4) })
        addView(shardsTv, LayoutParams(-1, -2).apply { topMargin = dp(8) })
        addView(ScrollView(context).apply { addView(list) }, LayoutParams(-1, 0, 1f).apply { topMargin = dp(10) })
        addView(tv("✕", 16f, Color.WHITE, true).apply {
            background = box(Color.rgb(35, 55, 78)); setPadding(dp(18), dp(10), dp(18), dp(10)); setOnClickListener { onClose() }
        }, LayoutParams(dp(160), -2).apply { gravity = Gravity.CENTER_HORIZONTAL; topMargin = dp(8) })
        render()
    }

    private fun card(title: String, cur: Boolean, body: List<Pair<String, String>>, reward: String?, btn: String, enabled: Boolean, gold: Boolean, onTap: () -> Unit) {
        val col = if (gold) Color.rgb(255, 209, 102) else Color.rgb(174, 185, 213)
        val c = LinearLayout(context).apply { orientation = VERTICAL; background = box(col); setPadding(dp(14), dp(12), dp(14), dp(12)) }
        c.addView(tv(title + if (cur) "   ✓ " + s("ng_active") else "", 17f, col, true))
        for ((k, v) in body) c.addView(LinearLayout(context).apply {
            addView(TextView(context).apply { text = k; textSize = 13f; setTextColor(Color.rgb(200, 215, 235)) }, LayoutParams(0, -2, 1f))
            addView(TextView(context).apply { text = v; textSize = 13f; setTextColor(Color.rgb(255, 209, 102)); typeface = android.graphics.Typeface.DEFAULT_BOLD })
        }, LayoutParams(-1, -2).apply { topMargin = dp(4) })
        if (reward != null) c.addView(tv("🎁 " + s("ng_reward") + ":  " + reward, 13f, Color.rgb(77, 255, 184)), LayoutParams(-1, -2).apply { topMargin = dp(8) })
        c.addView(tv(btn, 15f, if (enabled) Color.rgb(8, 12, 24) else Color.rgb(122, 136, 165), true).apply {
            background = GradientDrawable().apply { setColor(if (enabled) Color.rgb(82, 247, 255) else Color.rgb(20, 30, 50)); cornerRadius = dp(12).toFloat() }
            setPadding(dp(14), dp(10), dp(14), dp(10)); if (enabled) setOnClickListener { onTap() }
        }, LayoutParams(-1, -2).apply { topMargin = dp(10) })
        list.addView(c, LayoutParams(-1, -2).apply { bottomMargin = dp(10) })
    }

    private fun render() {
        list.removeAllViews()
        val sh = MetaStore.shards(context)
        shardsTv.text = "💎 $sh"
        val cur = NgPlus.current(context); val unl = NgPlus.unlocked(context)
        card("⚪ " + s("storyMode"), cur == 0, emptyList(), null, "▶ " + s("ng_enter"), true, false) {
            // original disables the current normal card; here it opens the story so the player is never stuck behind this panel
            if (cur == 0) onEnter() else { NgPlus.deactivate(context); Toast.makeText(context, "✓ " + s("ng_deactivated"), Toast.LENGTH_SHORT).show(); onClose() }
        }
        val mults = listOf(s("ng_hp_bonus") to "×2.00", s("ng_dmg_bonus") to "×1.50", s("ng_speed_bonus") to "×1.15", s("ng_shard_bonus") to "×1.5", s("ng_xp_bonus") to "×1.5")
        val label = when {
            cur == 1 -> "▶ " + s("ng_enter")
            unl < 1 -> "🔒 " + s("ng_locked_hint")
            sh < NgPlus.COST -> "💎 " + NgPlus.COST
            else -> "💎 " + NgPlus.COST + " · " + s("ng_unlock")
        }
        card("🌟 " + s("ng_level") + "1", cur == 1, mults, "💎 +2000   🎨 Skin", label, cur == 1 || (unl >= 1 && sh >= NgPlus.COST), true) {
            if (cur == 1) { onEnter(); return@card }
            val err = NgPlus.activate(context)
            if (err == null) { Toast.makeText(context, "🌟 " + s("ng_activated") + " — " + s("ng_title"), Toast.LENGTH_SHORT).show(); onEnter() }
            else { Toast.makeText(context, "❌ " + s(err), Toast.LENGTH_SHORT).show(); render() }
        }
    }
}
