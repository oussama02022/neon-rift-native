package com.oussama.neonrift

import android.content.Context
import android.graphics.Color
import android.graphics.drawable.GradientDrawable
import android.view.Gravity
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.TextView

/** storyLoadout.js: one permanent pistol + one chosen secondary weapon (id saved as storyWeaponId, "pistol" = none). */
object StoryLoadoutStore {
    private fun p(c: Context) = c.getSharedPreferences("neon_story_loadout", Context.MODE_PRIVATE)
    fun weaponId(c: Context) = p(c).getString("storyWeaponId", "pistol") ?: "pistol"
    fun save(c: Context, id: String) { p(c).edit().putString("storyWeaponId", id).apply() }

    /** STORY_WEAPON_UNLOCKS / storyGetUnlockedWeapons: unlock by the highest level reached. */
    val unlocks = listOf("shotgun" to 10, "smg" to 20, "flame" to 30, "railgun" to 40, "cryo" to 50, "rocket" to 60, "disc" to 70, "chain" to 80, "swarm" to 90, "grenade" to 100, "sniper" to 120, "rift" to 140)
    fun unlocked(c: Context, level: Int): List<String> {
        val max = maxOf(level, StoryStore.unlocked(c))
        return unlocks.filter { max >= it.second }.map { it.first }
    }

    /** storyApplyWeaponToPlayer */
    fun apply(c: Context, view: NativeGameView, level: Int) {
        val id = weaponId(c)
        if (id == "pistol" || id !in unlocked(c, level)) return
        val idx = WeaponData.list.indexOfFirst { it.id == id }
        if (idx >= 0) view.equipWeapon(idx)
    }
}

class StoryLoadoutView(ctx: Context, private val lang: String, private val level: Int, private val onStart: () -> Unit, private val onBack: () -> Unit) : LinearLayout(ctx) {
    private val ar = lang == "ar"
    private val grid = LinearLayout(ctx).apply { orientation = VERTICAL }
    private val sub = TextView(ctx)
    private val secondaries = StoryLoadoutStore.unlocked(ctx, level)
    private var selected: String? = StoryLoadoutStore.weaponId(ctx).takeIf { it in secondaries } ?: secondaries.lastOrNull()
    private fun dp(v: Int) = (v * resources.displayMetrics.density).toInt()
    private fun t(k: String) = StoryLoadoutStrings.t(lang, k)

    init {
        orientation = VERTICAL
        setBackgroundColor(Color.rgb(5, 8, 18))
        layoutDirection = if (ar) LAYOUT_DIRECTION_RTL else LAYOUT_DIRECTION_LTR
        setPadding(dp(14), dp(14), dp(14), dp(14))
        val bar = LinearLayout(ctx).apply { gravity = Gravity.CENTER_VERTICAL }
        bar.addView(TextView(ctx).apply { text = "✕"; textSize = 20f; setTextColor(Color.WHITE); setPadding(dp(10), dp(6), dp(10), dp(6)); setOnClickListener { onBack() } })
        bar.addView(TextView(ctx).apply { text = t("story_loadout"); textSize = 22f; setTextColor(Color.rgb(82, 247, 255)); typeface = android.graphics.Typeface.DEFAULT_BOLD; gravity = Gravity.CENTER }, LayoutParams(0, -2, 1f))
        bar.addView(TextView(ctx), LayoutParams(dp(40), 1))
        addView(bar, LayoutParams(-1, -2))
        sub.apply { textSize = 12f; setTextColor(Color.rgb(174, 185, 213)); gravity = Gravity.CENTER; setPadding(0, dp(6), 0, dp(10)) }
        addView(sub, LayoutParams(-1, -2))
        addView(ScrollView(ctx).apply { addView(grid) }, LayoutParams(-1, 0, 1f))
        addView(TextView(ctx).apply {
            text = t("story_startLevel"); textSize = 16f; setTextColor(Color.rgb(5, 8, 18)); typeface = android.graphics.Typeface.DEFAULT_BOLD; gravity = Gravity.CENTER
            background = GradientDrawable().apply { cornerRadius = dp(14).toFloat(); setColor(Color.rgb(82, 247, 255)) }
            setPadding(0, dp(14), 0, dp(14)); setOnClickListener { StoryLoadoutStore.save(ctx, selected ?: "pistol"); onStart() }
        }, LayoutParams(-1, -2).apply { topMargin = dp(10) })
        render()
    }

    private fun render() {
        grid.removeAllViews()
        sub.text = t(if (secondaries.isNotEmpty()) "story_loadoutSub2" else "story_loadoutSubNone")
        val g = if (ar) Gravity.END else Gravity.START
        for (id in listOf("pistol", "shotgun", "railgun", "rocket", "chain", "sniper", "grenade")) {
            val pistol = id == "pistol"
            val w = WeaponData.list.firstOrNull { it.id == id }
            val color = if (pistol) Color.rgb(82, 247, 255) else w?.color ?: continue
            val open = pistol || id in secondaries
            val sel = pistol || selected == id
            val card = LinearLayout(context).apply {
                orientation = VERTICAL
                alpha = if (open) 1f else .5f
                background = GradientDrawable().apply { cornerRadius = dp(14).toFloat(); setColor(Color.rgb(10, 16, 32)); setStroke(dp(2), if (sel && open) color else Color.rgb(40, 52, 82)) }
                setPadding(dp(14), dp(10), dp(14), dp(10))
                setOnClickListener { if (!pistol && open) { selected = id; render() } }
            }
            val name = (if (pistol) "🔫" else w!!.icon) + "  " + (if (pistol) WeaponSelectStrings.t(lang, "weapon_pistol_name") else WeaponData.t(lang, w!!.nameKey))
            card.addView(TextView(context).apply { text = name; textSize = 15f; setTextColor(color); typeface = android.graphics.Typeface.DEFAULT_BOLD; gravity = g })
            val tag = if (pistol) t("weapon_pistol_tag") else WeaponData.t(lang, w!!.tagKey)
            card.addView(TextView(context).apply { text = tag; textSize = 11f; setTextColor(color); gravity = g })
            val desc = when {
                pistol -> t("story_loadoutPistol")
                open -> WeaponData.t(lang, w!!.descKey)
                else -> "🔒 " + t("story_unlockAt") + " " + (StoryLoadoutStore.unlocks.firstOrNull { it.first == id }?.second ?: 0)
            }
            card.addView(TextView(context).apply { text = desc; textSize = 12f; setTextColor(Color.rgb(174, 185, 213)); gravity = g })
            if (!open) card.addView(TextView(context).apply { text = "🔒 " + t("story_locked"); textSize = 11f; gravity = g; setTextColor(Color.rgb(127, 140, 173)) })
            else if (sel) card.addView(TextView(context).apply { text = "✓ " + t(if (pistol) "story_loadoutPistol" else "story_selected"); textSize = 11f; gravity = g; setTextColor(Color.rgb(255, 209, 102)) })
            grid.addView(card, LayoutParams(-1, -2).apply { bottomMargin = dp(8) })
        }
    }
}
