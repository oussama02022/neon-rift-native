package com.oussama.neonrift

import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.RectF
import android.view.MotionEvent
import android.view.View
import kotlin.math.abs
import kotlin.math.max

/** Story picker (original #storyPanel): 20 chapter cards with progress; tapping an unlocked chapter shows its 10 levels. */
class NativeStoryView(
    context: Context,
    private val language: String,
    private val onPick: (Int) -> Unit,
    private val onClose: () -> Unit
) : View(context) {
    private val p = Paint()
    private val rtl get() = language == "ar"
    private var scale = 1f
    private var scroll = 0f; private var maxScroll = 0f
    private val kin = KineticScroll(this, { scroll }, { scroll = it }, { maxScroll }, { scale })
    private var chapterView = 0 // 0 = chapter list, n = levels of chapter n
    private class Hit(val kind: Int, val r: RectF, val n: Int) // 0 close, 1 chapter, 2 level, 3 back
    private val hits = ArrayList<Hit>()
    private fun mx(l: Float, w: Float) = if (rtl) 360f - l - w else l
    private fun s(k: String) = StoryStrings.t(language, k)
    private fun al() = if (rtl) Paint.Align.RIGHT else Paint.Align.LEFT
    private fun ax(left: Float, right: Float) = if (rtl) right else left
    private var toast = ""; private var toastUntil = 0L
    private val mono get() = NeonUi.mono

    private fun dim(c: Int, a: Float) = Color.argb((a * 255).toInt(), Color.red(c), Color.green(c), Color.blue(c))

    override fun onDraw(c: Canvas) {
        val w = width.toFloat(); val h = height.toFloat()
        scale = w / 360f; val lh = h / scale
        c.save(); c.scale(scale, scale)
        NeonUi.backdrop(c, 360f, lh, System.nanoTime() / 1e9f, p)
        hits.clear()
        val ctx = context
        var done = 0; var stars = 0
        for (l in 1..200) { val st = StoryStore.stars(ctx, l); if (st > 0) done++; stars += st }
        val unlocked = StoryStore.unlocked(ctx)
        // appbar
        val closeR = RectF(mx(10f, 44f), 12f, mx(10f, 44f) + 44f, 56f)
        NeonUi.round(c, closeR, 22f, Color.rgb(12, 20, 40), NeonUi.border, 1.2f, p)
        p.reset(); p.isAntiAlias = true; p.style = Paint.Style.STROKE; p.strokeWidth = 2.2f; p.strokeCap = Paint.Cap.ROUND; p.color = NeonUi.text
        c.drawLine(closeR.centerX() - 6f, closeR.centerY() - 6f, closeR.centerX() + 6f, closeR.centerY() + 6f, p)
        c.drawLine(closeR.centerX() + 6f, closeR.centerY() - 6f, closeR.centerX() - 6f, closeR.centerY() + 6f, p)
        hits.add(Hit(0, closeR, 0))
        val pill = RectF(mx(10f, 94f).let { if (rtl) 10f else 360f - 104f }, 12f, (if (rtl) 10f else 360f - 104f) + 94f, 56f)
        NeonUi.round(c, pill, 16f, Color.argb(60, 255, 209, 102), Color.argb(110, 255, 209, 102), 1.2f, p)
        NeonIcons.draw(c, "star", pill.left + 16f, pill.centerY(), 12f, NeonUi.gold, p)
        NeonUi.label(c, "$stars / 600", pill.left + 28f, pill.centerY() + 5f, 12f, NeonUi.gold, mono, Paint.Align.LEFT, 0f, p)
        NeonUi.label(c, s("storyMode"), 180f, 34f, 20f, Color.rgb(167, 139, 250), NeonUi.black, Paint.Align.CENTER, .04f, p)
        p.reset(); p.isAntiAlias = true; p.color = Color.rgb(167, 139, 250); c.drawRoundRect(RectF(166f, 41f, 194f, 43f), 1f, 1f, p)
        // subtitle
        NeonUi.label(c, s("storySub"), 180f, 78f, 11f, Color.rgb(100, 116, 139), NeonUi.bold, Paint.Align.CENTER, 0f, p)
        // summary bar
        val sum = RectF(10f, 96f, 350f, 142f)
        NeonUi.round(c, sum, 16f, Color.rgb(18, 22, 52), Color.argb(120, 167, 139, 250), 1.2f, p)
        NeonUi.label(c, "$done / 200", ax(sum.left + 16f, sum.right - 16f), sum.centerY() + 5f, 14f, Color.rgb(167, 139, 250), mono, al(), 0f, p)
        val sx = if (rtl) sum.left + 16f else sum.right - 16f
        NeonUi.label(c, "$stars / 3000", sx - (if (rtl) -22f else 22f), sum.centerY() + 5f, 14f, NeonUi.gold, mono, if (rtl) Paint.Align.LEFT else Paint.Align.RIGHT, 0f, p)
        NeonIcons.draw(c, "star", sx + (if (rtl) 8f else -8f), sum.centerY(), 14f, NeonUi.gold, p)

        val top = 154f
        val card = RectF(10f, top, 350f, lh - 10f)
        NeonUi.round(c, card, 20f, Color.rgb(9, 15, 32), Color.rgb(30, 40, 70), 1.2f, p)
        c.save(); c.clipRect(card.left + 4f, card.top + 4f, card.right - 4f, card.bottom - 4f)
        var y = card.top + 10f - scroll
        if (chapterView == 0) {
            for (ch in 1..20) {
                val start = (ch - 1) * 10 + 1
                val col = StoryStrings.colors[ch - 1]
                val open = start <= unlocked
                var cd = 0; var cs = 0
                for (l in start until start + 10) { val st = StoryStore.stars(ctx, l); if (st > 0) cd++; cs += st }
                val r = RectF(card.left + 10f, y, card.right - 10f, y + 84f)
                if (r.bottom > card.top && r.top < card.bottom) {
                    val ga = if (open) 1f else .55f
                    NeonUi.round(c, r, 16f, Color.rgb(10, 18, 38), dim(col, .35f * ga), 1.2f, p)
                    p.reset(); p.isAntiAlias = true; p.color = dim(col, ga)
                    c.drawRoundRect(if (rtl) RectF(r.right - 4f, r.top + 10f, r.right, r.bottom - 10f) else RectF(r.left, r.top + 10f, r.left + 4f, r.bottom - 10f), 2f, 2f, p)
                    val tix = if (rtl) r.right - 16f - 52f else r.left + 16f
                    val tile = RectF(tix, r.top + 16f, tix + 52f, r.top + 68f)
                    NeonUi.round(c, tile, 14f, dim(col, .12f), dim(col, .45f * ga), 1f, p)
                    if (open) NeonUi.label(c, "$ch", tile.centerX(), tile.centerY() + 9f, 26f, dim(col, 1f), mono, Paint.Align.CENTER, 0f, p)
                    else NeonIcons.draw(c, "lock", tile.centerX(), tile.centerY(), 22f, Color.rgb(148, 163, 184), p)
                    val tx0 = if (rtl) tile.left - 12f else tile.right + 12f
                    NeonUi.label(c, s("story_ch${ch}_name"), tx0, r.top + 28f, 15f, dim(col, ga), NeonUi.black, al(), 0f, p)
                    val bl = if (rtl) r.left + 16f else tx0; val br = if (rtl) tx0 else r.right - 16f
                    val bar = RectF(bl, r.top + 38f, br, r.top + 42f)
                    p.reset(); p.isAntiAlias = true; p.color = Color.argb(150, 5, 8, 20); c.drawRoundRect(bar, 2f, 2f, p)
                    val f = cd / 10f
                    if (f > 0) { p.color = col; c.drawRoundRect(if (rtl) RectF(bar.right - bar.width() * f, bar.top, bar.right, bar.bottom) else RectF(bar.left, bar.top, bar.left + bar.width() * f, bar.bottom), 2f, 2f, p) }
                    NeonUi.label(c, "$cd / 10", tx0, r.top + 62f, 12f, if (open) Color.rgb(148, 163, 184) else Color.rgb(71, 85, 105), mono, al(), 0f, p)
                    val sx2 = if (rtl) tx0 - 70f else tx0 + 74f
                    NeonIcons.draw(c, "star", sx2, r.top + 57f, 11f, dim(NeonUi.gold, ga), p)
                    NeonUi.label(c, "$cs / 30", sx2 + (if (rtl) -10f else 10f), r.top + 62f, 12f, dim(NeonUi.gold, ga), mono, al(), 0f, p)
                    hits.add(Hit(1, RectF(r.left, maxOf(r.top, card.top), r.right, minOf(r.bottom, card.bottom)), ch))
                }
                y += 93f
            }
        } else {
            val ch = chapterView; val col = StoryStrings.colors[ch - 1]
            val hd = RectF(card.left + 10f, y, card.right - 10f, y + 56f)
            NeonUi.round(c, hd, 14f, dim(col, .10f), dim(col, .45f), 1.2f, p)
            val back = RectF(if (rtl) hd.right - 100f else hd.left + 8f, hd.top + 10f, (if (rtl) hd.right - 100f else hd.left + 8f) + 92f, hd.top + 46f)
            NeonUi.round(c, back, 10f, Color.rgb(5, 8, 20), col, 1.2f, p)
            NeonUi.label(c, (if (rtl) "→ " else "← ") + s("story_back_chapters"), back.centerX(), back.centerY() + 5f, 12f, col, NeonUi.black, Paint.Align.CENTER, 0f, p)
            hits.add(Hit(3, back, 0))
            NeonUi.label(c, s("story_ch${ch}_name"), if (rtl) hd.left + 12f else hd.right - 12f, hd.top + 25f, 14f, col, NeonUi.black, if (rtl) Paint.Align.LEFT else Paint.Align.RIGHT, 0f, p)
            NeonUi.label(c, "${s("story_chapter_levels")} ${(ch - 1) * 10 + 1}-${ch * 10}", if (rtl) hd.left + 12f else hd.right - 12f, hd.top + 44f, 10f, Color.rgb(135, 147, 177), NeonUi.bold, if (rtl) Paint.Align.LEFT else Paint.Align.RIGHT, 0f, p)
            y += 68f
            val cell = 56f; val g = 8f; val x0 = card.left + (card.width() - (5 * cell + 4 * g)) / 2f
            for (i in 0 until 10) {
                val lvl = (ch - 1) * 10 + i + 1; val row = i / 5; val cl = i % 5
                val x = if (rtl) x0 + (4 - cl) * (cell + g) else x0 + cl * (cell + g)
                val r = RectF(x, y + row * (cell + g), x + cell, y + row * (cell + g) + cell)
                val open = lvl <= unlocked; val st = StoryStore.stars(ctx, lvl)
                val boss = lvl % 10 == 0; val elite = lvl % 10 == 9
                val bc = if (!open) Color.rgb(58, 69, 96) else if (boss) Color.rgb(255, 77, 109) else if (elite) Color.rgb(255, 209, 102) else if (st > 0) Color.rgb(77, 255, 184) else Color.argb(31, 255, 255, 255)
                NeonUi.round(c, r, 12f, if (boss && open) Color.rgb(26, 5, 16) else if (elite && open) Color.rgb(26, 18, 8) else if (st > 0) Color.rgb(10, 36, 22) else Color.rgb(10, 15, 30), bc, 1.5f, p)
                if (open) {
                    NeonUi.label(c, "$lvl", r.centerX(), r.centerY() + 6f, 17f, if (boss) Color.rgb(255, 77, 109) else if (elite) Color.rgb(255, 209, 102) else if (st > 0) Color.rgb(77, 255, 184) else Color.WHITE, mono, Paint.Align.CENTER, 0f, p)
                    for (k in 1..3) NeonIcons.draw(c, "star", r.centerX() + (k - 2) * 11f, r.bottom - 8f, 9f, if (st >= k) NeonUi.gold else Color.rgb(58, 69, 96), p)
                    if (boss) EmojiIcons.draw(c, "👑", r.right - 9f, r.top + 9f, 11f, p) else if (elite) EmojiIcons.draw(c, "⚔️", r.right - 9f, r.top + 9f, 11f, p)
                } else NeonIcons.draw(c, "lock", r.centerX(), r.centerY(), 18f, Color.rgb(58, 69, 96), p)
                hits.add(Hit(2, RectF(r.left, maxOf(r.top, card.top), r.right, minOf(r.bottom, card.bottom)), lvl))
            }
            y += 2 * (cell + g)
        }
        maxScroll = max(0f, y + scroll - (card.bottom - 10f))
        c.restore()
        if (toast.isNotEmpty() && System.currentTimeMillis() < toastUntil) {
            val tr = RectF(80f, lh - 70f, 280f, lh - 34f)
            NeonUi.round(c, tr, 18f, Color.argb(235, 12, 20, 40), NeonUi.border, 1f, p)
            NeonUi.label(c, toast, 180f, tr.centerY() + 5f, 13f, NeonUi.text, NeonUi.bold, Paint.Align.CENTER, 0f, p)
            postInvalidateDelayed(300)
        }
        c.restore()
    }

    private var downX = 0f; private var downY = 0f; private var moved = false; private var start = 0f
    override fun onTouchEvent(e: MotionEvent): Boolean {
        kin.onTouch(e, moved)
        when (e.actionMasked) {
            MotionEvent.ACTION_DOWN -> { downX = e.x; downY = e.y; moved = false; start = scroll }
            MotionEvent.ACTION_MOVE -> {
                if (abs(e.y - downY) > 12f) moved = true
                if (moved) { scroll = (start - (e.y - downY) / scale).coerceIn(0f, maxScroll); invalidate() }
            }
            MotionEvent.ACTION_UP -> if (!moved) {
                val h = hits.lastOrNull { it.r.contains(e.x / scale, e.y / scale) } ?: return true
                if (h.kind != 0) UiSound.click()
                val unlocked = StoryStore.unlocked(context)
                when (h.kind) {
                    0 -> UiSound.closeThen(onClose)
                    3 -> { chapterView = 0; scroll = 0f }
                    1 -> if ((h.n - 1) * 10 + 1 <= unlocked) { chapterView = h.n; scroll = 0f } else say("🔒 " + s("story_locked"))
                    2 -> if (h.n <= unlocked) onPick(h.n) else say("🔒 " + s("story_locked"))
                }
                invalidate()
            }
        }
        return true
    }
    private fun say(t: String) { toast = t; toastUntil = System.currentTimeMillis() + 1500; invalidate() }
}

/** Story progress: stars per level (0..3). A level is unlocked once the previous one has at least one star. */
object StoryStore {
    private fun p(c: Context) = c.getSharedPreferences("neon_story", Context.MODE_PRIVATE)
    fun stars(c: Context, level: Int) = p(c).getInt("stars_$level", 0)
    fun unlocked(c: Context): Int { var n = 1; while (n < 200 && stars(c, n) > 0) n++; return n }
    fun record(c: Context, level: Int, stars: Int) { if (stars > stars(c, level)) p(c).edit().putInt("stars_$level", stars).apply() }
}
