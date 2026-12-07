package com.oussama.neonrift

import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.LinearGradient
import android.graphics.Paint
import android.graphics.RectF
import android.graphics.Shader
import android.view.MotionEvent
import android.view.View
import kotlin.math.abs
import kotlin.math.max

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

/** Loadout screen (original #storyLoadout): permanent pistol + one chosen secondary weapon, drawn like the original cards. */
class StoryLoadoutView(ctx: Context, private val lang: String, private val level: Int, private val onStart: () -> Unit, private val onBack: () -> Unit) : View(ctx) {
    private val rtl = lang == "ar"
    private val p = Paint()
    private val secondaries = StoryLoadoutStore.unlocked(ctx, level)
    private var selected: String? = StoryLoadoutStore.weaponId(ctx).takeIf { it in secondaries } ?: secondaries.lastOrNull()
    private fun t(k: String) = StoryLoadoutStrings.t(lang, k)
    private var scale = 1f
    private var scroll = 0f; private var maxScroll = 0f
    private val kin = KineticScroll(this, { scroll }, { scroll = it }, { maxScroll }, { scale })
    private val closeHit = RectF(); private val startHit = RectF()
    private class Hit(val r: RectF, val id: String)
    private val hits = ArrayList<Hit>()
    private var toast = ""; private var toastUntil = 0L
    private val ids = listOf("pistol", "shotgun", "railgun", "rocket", "chain", "sniper", "grenade")
    init { isClickable = true }
    private fun mx(l: Float, w: Float) = if (rtl) 360f - l - w else l
    private fun al() = if (rtl) Paint.Align.RIGHT else Paint.Align.LEFT

    override fun onDraw(c: Canvas) {
        scale = width / 360f; val lh = height / scale
        c.save(); c.scale(scale, scale)
        NeonUi.backdrop(c, 360f, lh, System.nanoTime() / 1e9f, p)
        closeHit.set(mx(20f, 40f), 24f, mx(20f, 40f) + 40f, 64f)
        NeonUi.round(c, closeHit, 20f, Color.rgb(12, 20, 40), NeonUi.border, 1.2f, p)
        p.reset(); p.isAntiAlias = true; p.style = Paint.Style.STROKE; p.strokeWidth = 2.2f; p.strokeCap = Paint.Cap.ROUND; p.color = NeonUi.text
        c.drawLine(closeHit.centerX() - 6f, closeHit.centerY() - 6f, closeHit.centerX() + 6f, closeHit.centerY() + 6f, p)
        c.drawLine(closeHit.centerX() + 6f, closeHit.centerY() - 6f, closeHit.centerX() - 6f, closeHit.centerY() + 6f, p)
        NeonUi.label(c, t("story_loadout"), 180f, 50f, 20f, NeonUi.cyan, NeonUi.black, Paint.Align.CENTER, .04f, p)
        p.reset(); p.isAntiAlias = true; p.style = Paint.Style.STROKE; p.strokeWidth = 2f; p.strokeCap = Paint.Cap.ROUND; p.color = NeonUi.purple
        c.drawLine(168f, 58f, 192f, 58f, p)
        NeonUi.label(c, t(if (secondaries.isNotEmpty()) "story_loadoutSub2" else "story_loadoutSubNone"), 180f, 82f, 11f, NeonUi.slate, NeonUi.bold, Paint.Align.CENTER, 0f, p)
        // start button
        startHit.set(10f, lh - 60f, 350f, lh - 14f)
        p.reset(); p.isAntiAlias = true
        p.shader = LinearGradient(startHit.left, 0f, startHit.right, 0f, NeonUi.cyan, Color.rgb(236, 72, 153), Shader.TileMode.CLAMP)
        c.drawRoundRect(startHit, 14f, 14f, p); p.shader = null
        NeonUi.label(c, t("story_startLevel"), startHit.centerX(), startHit.centerY() + 5f, 15f, Color.rgb(8, 12, 24), NeonUi.black, Paint.Align.CENTER, 0f, p)
        // list
        val panel = RectF(10f, 100f, 350f, startHit.top - 10f)
        NeonUi.round(c, panel, 18f, Color.argb(210, 8, 14, 30), Color.argb(90, 82, 247, 255), 1.1f, p)
        c.save(); c.clipRect(panel.left + 1f, panel.top + 1f, panel.right - 1f, panel.bottom - 1f)
        hits.clear()
        var y = panel.top + 10f - scroll
        for (id in ids) {
            val pistol = id == "pistol"
            val w = WeaponData.list.firstOrNull { it.id == id }
            val color = if (pistol) NeonUi.cyan else w?.color ?: continue
            val open = pistol || id in secondaries
            val sel = open && (pistol || selected == id)
            val r = RectF(panel.left + 10f, y, panel.right - 10f, y + 86f)
            if (r.bottom > panel.top && r.top < panel.bottom) {
                val a = if (open) 1f else .55f
                val gold = Color.rgb(255, 209, 102)
                NeonUi.round(c, r, 14f, Color.rgb(10, 16, 30), if (sel) gold else Color.argb((120 * a).toInt(), 148, 163, 184), if (sel) 2f else 1.1f, p, if (sel) Color.argb(70, 255, 209, 102) else 0)
                p.reset(); p.isAntiAlias = true; p.style = Paint.Style.STROKE; p.strokeWidth = 3f; p.strokeCap = Paint.Cap.ROUND; p.color = Color.argb((200 * a).toInt(), 226, 232, 240)
                val ax = if (rtl) r.right - 1.5f else r.left + 1.5f
                c.drawLine(ax, r.top + 14f, ax, r.bottom - 14f, p)
                val tx0 = if (rtl) r.right - 14f - 46f else r.left + 14f
                val tile = RectF(tx0, r.top + 14f, tx0 + 46f, r.top + 60f)
                NeonUi.round(c, tile, 12f, Color.rgb(14, 22, 40), color and 0x00FFFFFF or ((200 * a).toInt() shl 24), 1.4f, p)
                EmojiIcons.draw(c, if (pistol) "🔫" else w!!.icon, tile.centerX(), tile.centerY(), 24f, p, color)
                val tx = if (rtl) tile.left - 10f else tile.right + 10f
                val name = if (pistol) WeaponSelectStrings.t(lang, "weapon_pistol_name") else WeaponData.t(lang, w!!.nameKey)
                NeonUi.label(c, name, tx, r.top + 26f, 14f, color and 0x00FFFFFF or ((255 * a).toInt() shl 24), NeonUi.black, al(), 0f, p)
                val tag = if (pistol) t("weapon_pistol_tag") else WeaponData.t(lang, w!!.tagKey)
                p.reset(); p.textSize = 10f; p.typeface = NeonUi.bold
                val tw = p.measureText(tag) + 16f
                val tr = if (rtl) RectF(tx - tw, r.top + 33f, tx, r.top + 50f) else RectF(tx, r.top + 33f, tx + tw, r.top + 50f)
                NeonUi.round(c, tr, 6f, color and 0x00FFFFFF or 0x22000000, color and 0x00FFFFFF or 0x88000000.toInt(), 1f, p)
                NeonUi.label(c, tag, tr.centerX(), tr.centerY() + 3.5f, 10f, color, NeonUi.bold, Paint.Align.CENTER, 0f, p)
                val desc = when {
                    pistol -> t("weapon_pistol_desc")
                    open -> WeaponData.t(lang, w!!.descKey)
                    else -> "🔒 " + t("story_unlockAt") + " " + (StoryLoadoutStore.unlocks.firstOrNull { it.first == id }?.second ?: 0)
                }
                NeonUi.label(c, desc, tx, r.top + 70f, 11.5f, NeonUi.slate, NeonUi.bold, al(), 0f, p)
                if (!open) NeonIcons.draw(c, "lock", if (rtl) r.left + 20f else r.right - 20f, r.top + 22f, 16f, Color.rgb(148, 163, 184), p)
                else if (sel) {
                    val st = "✓ " + t(if (pistol) "story_loadoutPistol" else "story_selected")
                    p.reset(); p.textSize = 10f; p.typeface = NeonUi.black
                    val bw = p.measureText(st) + 16f
                    val br = if (rtl) RectF(r.left + 8f, r.top + 8f, r.left + 8f + bw, r.top + 26f) else RectF(r.right - 8f - bw, r.top + 8f, r.right - 8f, r.top + 26f)
                    NeonUi.round(c, br, 9f, gold, gold, 1f, p)
                    NeonUi.label(c, st, br.centerX(), br.centerY() + 3.5f, 10f, Color.rgb(40, 28, 4), NeonUi.black, Paint.Align.CENTER, 0f, p)
                }
                hits.add(Hit(RectF(r.left, max(r.top, panel.top), r.right, minOf(r.bottom, panel.bottom)), id))
            }
            y += 94f
        }
        maxScroll = max(0f, y + scroll - panel.bottom + 4f)
        c.restore()
        if (toast.isNotEmpty() && System.currentTimeMillis() < toastUntil) {
            val tr = RectF(100f, lh - 120f, 260f, lh - 84f)
            NeonUi.round(c, tr, 18f, Color.argb(235, 12, 20, 40), NeonUi.border, 1f, p)
            NeonUi.label(c, toast, 180f, tr.centerY() + 5f, 13f, NeonUi.text, NeonUi.bold, Paint.Align.CENTER, 0f, p)
            postInvalidateDelayed(300)
        }
        c.restore()
    }

    private var downY = 0f; private var moved = false; private var start = 0f
    override fun onTouchEvent(e: MotionEvent): Boolean {
        kin.onTouch(e, moved)
        when (e.actionMasked) {
            MotionEvent.ACTION_DOWN -> { downY = e.y; moved = false; start = scroll }
            MotionEvent.ACTION_MOVE -> {
                if (abs(e.y - downY) > 12f) moved = true
                if (moved) { scroll = (start - (e.y - downY) / scale).coerceIn(0f, maxScroll); invalidate() }
            }
            MotionEvent.ACTION_UP -> if (!moved) {
                val x = e.x / scale; val y = e.y / scale
                if (closeHit.contains(x, y)) { UiSound.closeThen(onBack); return true }
                if (startHit.contains(x, y)) { UiSound.click(); StoryLoadoutStore.save(context, selected ?: "pistol"); onStart(); return true }
                val h = hits.lastOrNull { it.r.contains(x, y) } ?: return true
                if (h.id == "pistol") { UiSound.click(); return true }
                if (h.id in secondaries) { UiSound.click(); selected = h.id }
                else { UiSound.error(); toast = "🔒 " + t("story_locked"); toastUntil = System.currentTimeMillis() + 1500 }
                invalidate()
            }
        }
        return true
    }
}
