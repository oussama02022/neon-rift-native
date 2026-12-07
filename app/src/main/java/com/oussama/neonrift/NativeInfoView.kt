package com.oussama.neonrift

import android.content.Context
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.graphics.Canvas
import android.graphics.Rect
import android.graphics.Color
import android.graphics.Paint
import android.graphics.RectF
import android.view.MotionEvent
import android.view.View
import kotlin.math.abs
import kotlin.math.max

/** Info database (original #info panel): Enemies / Bosses tabs with an icon tile, name, description and boss pattern. */
class NativeInfoView(context: Context, private val language: String, private val onClose: () -> Unit) : View(context) {
    private val p = Paint()
    private val rtl get() = language == "ar"
    private var scale = 1f
    private var tab = 0
    private var scroll = 0f; private var maxScroll = 0f
    private val kin = KineticScroll(this, { scroll }, { scroll = it }, { maxScroll }, { scale })
    private val closeHit = RectF(); private val tabHits = arrayOf(RectF(), RectF())
    private fun s(k: String) = InfoData.t(language, k)
    private val enemyType = mapOf("chaser" to 0, "speeder" to 1, "swarm" to 2, "shooter" to 3, "tank" to 4, "bomber" to 5, "splitter" to 6, "berserker" to 7, "sniper" to 8,
        "orbiter" to 9, "healer" to 10, "ghost" to 11, "elite" to 12, "dasher" to 13, "minelayer" to 14, "vortex" to 15, "lancer" to 16, "hive" to 17)  // Data.h EnemyType order
    private fun isSeen(e: InfoData.Entry): Boolean {
        InfoSeen.get(context)
        if (e.id.startsWith("story_")) return if (tab == 0) InfoStoryData.enemies.indexOfFirst { it.id == e.id }.let { it >= 0 && InfoSeen.enemies and (1L shl (18 + it)) != 0L } else InfoStoryData.bossIds.indexOf(e.id).let { it >= 0 && InfoSeen.storyBosses and (1L shl it) != 0L }
        return if (tab == 0) enemyType[e.id]?.let { InfoSeen.enemies and (1L shl it) != 0L } ?: false
        else e.id.removePrefix("boss_").toIntOrNull()?.let { InfoSeen.bosses and (1L shl it) != 0L } ?: false
    }
    /** info.js stats row: enemies hp / speed / dmg / touch / bullet; bosses speed / bullet (or ?) / touch. */
    private fun statChips(e: InfoData.Entry): List<Pair<Int, String>> {
        val cyan = Color.rgb(82, 247, 255); val gold = Color.rgb(255, 209, 102); val white = Color.WHITE; val org = Color.rgb(255, 159, 67); val red = Color.rgb(255, 77, 109)
        if (e.id.startsWith("story_")) {
            if (tab == 0) { val v = InfoStoryData.enemyStats[e.id] ?: return emptyList()
                return buildList { add(red to "${v[0]}"); add(gold to "${v[1]}"); add(white to "${v[2]}"); if (v[3] > 0) add(org to "${v[3]}"); if (v[4] > 0) add(red to "${v[4]}") } }
            val b = InfoStoryData.bossStats[e.id] ?: return emptyList()
            return buildList { add(gold to "${b[0]}"); add(white to (if (b[1] > 0) "${b[1]}" else "?")) }
        }
        if (tab == 0) {
            val v = InfoStats.enemy[e.id] ?: return emptyList()
            return buildList { add(red to "${v[0]}"); add(gold to "${v[1]}"); add(white to "${v[2]}"); if (v[3] > 0) add(org to "${v[3]}"); if (v[4] > 0) add(red to "${v[4]}") }
        }
        val b = InfoStats.boss.getOrNull(e.id.removePrefix("boss_").toIntOrNull() ?: -1) ?: return emptyList()
        return buildList { add(gold to "${b[0]}"); add(white to (if (b[1] > 0) "${b[1]}" else "?")); if (b[2] > 0) add(org to "${b[2]}") }
    }

    // Same sprites as in-game (11x11 atlas layout: enemy_0..13, player, boss_0..19 ...): C++ art overlay + boss PNGs from assets.
    private val cell = ArtSheet.CELL; private val cells = ArtSheet.CELLS
    private val enemyCell = mapOf("chaser" to 0, "speeder" to 1, "swarm" to 2, "shooter" to 3, "tank" to 4, "bomber" to 5, "splitter" to 6, "berserker" to 7,
        "sniper" to 8, "orbiter" to 9, "healer" to 10, "ghost" to 11, "elite" to 12, "dasher" to 13)
    private fun spriteCell(id: String): Int? = enemyCell[id] ?: id.removePrefix("boss_").toIntOrNull()?.takeIf { id.startsWith("boss_") && it in 0..19 }?.let { 15 + it }
    private fun ensureSheet(): Bitmap? = ArtSheet.get(context)
    private val srcR = Rect(); private val dstR = RectF()
    private fun mx(l: Float, w: Float) = if (rtl) 360f - l - w else l
    private fun al(left: Boolean) = if (left != rtl) Paint.Align.LEFT else Paint.Align.RIGHT
    private fun pick(m: Map<String, String>) = m[language] ?: m["en"] ?: m.values.firstOrNull() ?: ""

    private val wrapCache = HashMap<String, List<String>>()
    private fun wrap(t: String, maxW: Float, size: Float): List<String> =
        wrapCache.getOrPut("$language|$maxW|$size|$t") { wrapRaw(t, maxW, size) }
    private fun wrapRaw(t: String, maxW: Float, size: Float): List<String> {
        p.reset(); p.textSize = size; p.typeface = NeonUi.bold
        val out = ArrayList<String>(); var line = ""
        val cjk = language == "zh" || language == "ja"
        val parts = if (cjk) t.map { it.toString() } else t.split(" ")
        for (w in parts) {
            val cand = if (line.isEmpty()) w else if (cjk) line + w else "$line $w"
            if (p.measureText(cand) > maxW && line.isNotEmpty()) { out.add(line); line = w } else line = cand
        }
        if (line.isNotEmpty()) out.add(line)
        return out
    }

    override fun onDraw(c: Canvas) {
        val w = width.toFloat(); val h = height.toFloat()
        scale = w / 360f; val lh = h / scale
        c.save(); c.scale(scale, scale)
        NeonUi.backdrop(c, 360f, lh, System.nanoTime() / 1e9f, p)
        closeHit.set(mx(20f, 40f), 24f, mx(20f, 40f) + 40f, 64f)
        NeonUi.round(c, closeHit, 20f, Color.rgb(12, 20, 40), NeonUi.border, 1.2f, p)
        p.reset(); p.isAntiAlias = true; p.style = Paint.Style.STROKE; p.strokeWidth = 2.2f; p.strokeCap = Paint.Cap.ROUND; p.color = NeonUi.text
        c.drawLine(closeHit.centerX() - 6f, closeHit.centerY() - 6f, closeHit.centerX() + 6f, closeHit.centerY() + 6f, p)
        c.drawLine(closeHit.centerX() + 6f, closeHit.centerY() - 6f, closeHit.centerX() - 6f, closeHit.centerY() + 6f, p)
        NeonUi.gradientTitle(c, s("infoTitle"), 180f, 50f, 20f, .04f, p)
        NeonUi.label(c, s("infoSub"), 180f, 78f, 11.5f, NeonUi.slate, NeonUi.bold, Paint.Align.CENTER, 0f, p)
        // tabs
        for (i in 0..1) {
            val r = tabHits[i]; r.set(24f + i * 160f, 92f, 24f + i * 160f + 152f, 124f)
            val on = i == tab
            NeonUi.round(c, r, 14f, if (on) Color.rgb(10, 36, 52) else Color.rgb(11, 18, 36), if (on) NeonUi.cyan else NeonUi.border, if (on) 1.6f else 1.1f, p)
            NeonUi.label(c, s(if (i == 0) "tabEnemies" else "tabBosses"), r.centerX(), r.centerY() + 5f, 13.5f, if (on) NeonUi.text else Color.rgb(100, 116, 139), NeonUi.black, Paint.Align.CENTER, .03f, p)
        }
        val top = 132f
        c.save(); c.clipRect(0f, top, 360f, lh)
        var y = top + 4f - scroll
        val sections = if (tab == 0) listOf(Triple("🌌", s("info_endlessEnemies"), InfoData.enemies), Triple("📖", InfoStoryData.titleEnemies[language] ?: InfoStoryData.titleEnemies["en"] ?: "", InfoStoryData.enemies))
        else listOf(Triple("🌌", s("info_endlessBosses"), InfoData.bosses), Triple("📖", InfoStoryData.titleBosses[language] ?: InfoStoryData.titleBosses["en"] ?: "", InfoStoryData.bosses))
        for ((emoji, title, list) in sections) {
        EmojiIcons.draw(c, emoji, if (rtl) 334f else 26f, y + 9f, 16f, p)
        NeonUi.label(c, title, if (rtl) 320f else 42f, y + 14f, 12f, NeonUi.cyan, NeonUi.black, al(true), .05f, p)
        run {  // info-section-count pill: seen / total
            InfoSeen.get(context)
            val seenN = list.count { isSeen(it) }
            val pill = if (rtl) RectF(16f, y - 3f, 76f, y + 19f) else RectF(284f, y - 3f, 344f, y + 19f)
            NeonUi.round(c, pill, 7f, Color.argb(40, 82, 247, 255), Color.argb(110, 82, 247, 255), 1f, p)
            NeonUi.label(c, "$seenN / ${list.size}", pill.centerX(), pill.centerY() + 4f, 11f, NeonUi.cyan, NeonUi.mono, Paint.Align.CENTER, 0f, p)
        }
        y += 26f
        for (e in list) {
            val seen = isSeen(e)
            val name = if (tab == 1) pick(e.names) + " " + BossRanks.endless.getOrElse(e.id.removePrefix("boss_").toIntOrNull() ?: -1) { "" } else pick(e.names); val desc = pick(e.descs)
            val textW = 328f - 14f - 46f - 12f - 14f
            val lines = wrap(desc, textW, 11.5f)
            val pat = e.pattern?.let { val t = s("pattern_$it"); if (t == "pattern_$it") it.replace('_', ' ') else t }
            val stats = if (seen) statChips(e) else emptyList()
            val ch = if (!seen) 70f else max(70f, 34f + lines.size * 15f + (if (pat != null) 22f else 0f) + (if (stats.isNotEmpty()) 26f else 0f) + 10f)
            val r = RectF(16f, y, 344f, y + ch)
            if (r.bottom > top && r.top < lh && !seen) {  // .info-card-v2.locked: dashed lock tile, ???, hint
                NeonUi.round(c, r, 14f, Color.rgb(10, 18, 34), Color.argb(90, 120, 135, 165), 1.2f, p)
                val ix = if (rtl) r.right - 14f - 46f else r.left + 14f
                val tile = RectF(ix, r.top + 12f, ix + 46f, r.top + 58f)
                NeonUi.round(c, tile, 12f, Color.rgb(8, 12, 24), Color.argb(110, 120, 135, 165), 1f, p)
                EmojiIcons.draw(c, "🔒", tile.centerX(), tile.centerY(), 24f, p, Color.rgb(150, 160, 185))
                val tx = if (rtl) tile.left - 12f else tile.right + 12f
                NeonUi.label(c, "? ? ?", tx, r.top + 30f, 15f, Color.rgb(100, 116, 139), NeonUi.black, al(true), 0f, p)
                NeonUi.label(c, if (tab == 0) InfoLocked.enemy(language) else InfoLocked.boss(language), tx, r.top + 50f, 11.5f, Color.rgb(100, 116, 139), NeonUi.bold, al(true), 0f, p)
            } else if (r.bottom > top && r.top < lh) {
                NeonUi.round(c, r, 14f, Color.rgb(10, 20, 36), e.color and 0x00FFFFFF or 0x99000000.toInt(), 1.2f, p)
                val ix = if (rtl) r.right - 14f - 46f else r.left + 14f
                val tile = RectF(ix, r.top + 12f, ix + 46f, r.top + 58f)
                NeonUi.round(c, tile, 12f, Color.rgb(14, 24, 40), e.color and 0x00FFFFFF or 0x66000000, 1f, p, e.color and 0x00FFFFFF or 0x44000000)
                val sc = spriteCell(e.id); val sh = if (sc != null) ensureSheet() else null
                if (sc != null && sh != null) {
                    srcR.set((sc % cells) * cell, (sc / cells) * cell, (sc % cells) * cell + cell, (sc / cells) * cell + cell)
                    dstR.set(tile.left + 3f, tile.top + 3f, tile.right - 3f, tile.bottom - 3f)
                    p.reset(); p.isFilterBitmap = true; c.drawBitmap(sh, srcR, dstR, p)
                } else EmojiIcons.draw(c, e.icon, tile.centerX(), tile.centerY(), 28f, p, e.color)
                val tx = if (rtl) tile.left - 12f else tile.right + 12f
                NeonUi.label(c, name, tx, r.top + 28f, 15f, NeonUi.text, NeonUi.black, al(true), 0f, p)
                var ly = r.top + 46f
                for (ln in lines) { NeonUi.label(c, ln, tx, ly, 11.5f, NeonUi.slate, NeonUi.bold, al(true), 0f, p); ly += 15f }
                if (pat != null) {
                    p.reset(); p.textSize = 10.5f; p.typeface = NeonUi.bold
                    val pw = p.measureText(pat) + 18f
                    val pr = if (rtl) RectF(tx - pw, ly - 4f, tx, ly + 14f) else RectF(tx, ly - 4f, tx + pw, ly + 14f)
                    NeonUi.round(c, pr, 8f, Color.rgb(24, 20, 44), Color.rgb(90, 70, 150), 1f, p)
                    NeonUi.label(c, pat, pr.centerX(), pr.centerY() + 4f, 10.5f, NeonUi.purple, NeonUi.bold, Paint.Align.CENTER, 0f, p)
                    ly += 22f
                }
                if (stats.isNotEmpty()) {  // .info-stats-row: dot + value chips
                    var cx = if (rtl) tx else tx
                    for ((col, v) in stats) {
                        val cw = 14f + p.apply { reset(); textSize = 11f; typeface = NeonUi.mono }.measureText(v) + 12f
                        val cr = if (rtl) RectF(cx - cw, ly - 8f, cx, ly + 10f) else RectF(cx, ly - 8f, cx + cw, ly + 10f)
                        NeonUi.round(c, cr, 7f, Color.rgb(6, 12, 24), Color.argb(90, 120, 135, 165), 1f, p)
                        p.reset(); p.isAntiAlias = true; p.color = col
                        c.drawCircle(if (rtl) cr.right - 9f else cr.left + 9f, cr.centerY(), 3.2f, p)
                        NeonUi.label(c, v, if (rtl) cr.right - 16f else cr.left + 16f, cr.centerY() + 4f, 11f, NeonUi.text, NeonUi.mono, al(true), 0f, p)
                        cx += if (rtl) -(cw + 5f) else (cw + 5f)
                    }
                }
            }
            y += ch + 10f
        }
        y += 6f
        }
        maxScroll = max(0f, y + scroll - lh + 10f)
        c.restore()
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
                if (closeHit.contains(x, y)) UiSound.closeThen(onClose)
                else for (i in 0..1) if (tabHits[i].contains(x, y) && tab != i) { UiSound.click(); tab = i; scroll = 0f; invalidate() }
            }
        }
        return true
    }
}
