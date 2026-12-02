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

/** Story level picker: 20 chapters x 10 levels, boss on every 10th, stars from [StoryStore]. Locked until the previous level is won. */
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
    private class Hit(val r: RectF, val level: Int)
    private val hits = ArrayList<Hit>()
    private fun mx(l: Float, w: Float) = if (rtl) 360f - l - w else l
    private fun title() = if (language == "ar") "القصة" else "STORY"
    private fun chapter(n: Int) = if (language == "ar") "الفصل $n" else "CHAPTER $n"

    init { // scroll so that the first unlocked level is visible
        val next = StoryStore.unlocked(context)
        scroll = ((next - 1) / 5 * 58f + ((next - 1) / 10) * 30f - 120f).coerceAtLeast(0f)
    }

    override fun onDraw(c: Canvas) {
        val w = width.toFloat(); val h = height.toFloat()
        scale = w / 360f; val lh = h / scale
        c.save(); c.scale(scale, scale)
        NeonUi.backdrop(c, 360f, lh, System.nanoTime() / 1e9f, p)
        hits.clear()
        val closeR = RectF(mx(20f, 40f), 24f, mx(20f, 40f) + 40f, 64f)
        NeonUi.round(c, closeR, 20f, Color.rgb(12, 20, 40), NeonUi.border, 1.2f, p)
        p.reset(); p.isAntiAlias = true; p.style = Paint.Style.STROKE; p.strokeWidth = 2.2f; p.strokeCap = Paint.Cap.ROUND; p.color = NeonUi.text
        c.drawLine(closeR.centerX() - 6f, closeR.centerY() - 6f, closeR.centerX() + 6f, closeR.centerY() + 6f, p)
        c.drawLine(closeR.centerX() + 6f, closeR.centerY() - 6f, closeR.centerX() - 6f, closeR.centerY() + 6f, p)
        hits.add(Hit(closeR, -1))
        NeonUi.gradientTitle(c, title(), 180f, 52f, 26f, .12f, p)

        val top = 80f; val unlocked = StoryStore.unlocked(context)
        c.save(); c.clipRect(0f, top, 360f, lh)
        var y = top + 6f - scroll
        val size = 48f; val gap = 10f; val left = (360f - (5 * size + 4 * gap)) / 2f
        for (ch in 0 until 20) {
            NeonUi.label(c, chapter(ch + 1), if (rtl) 340f else 20f, y + 16f, 12.5f, NeonUi.cyan, NeonUi.black, if (rtl) Paint.Align.RIGHT else Paint.Align.LEFT, .15f, p)
            y += 26f
            for (row in 0 until 2) {
                for (col in 0 until 5) {
                    val lvl = ch * 10 + row * 5 + col + 1
                    val x = if (rtl) left + (4 - col) * (size + gap) else left + col * (size + gap)
                    val r = RectF(x, y, x + size, y + size)
                    if (r.bottom > top && r.top < lh) {
                        val locked = lvl > unlocked; val boss = lvl % 10 == 0; val stars = StoryStore.stars(context, lvl)
                        val accent = if (locked) Color.rgb(51, 65, 85) else if (boss) NeonUi.pink else if (stars > 0) NeonUi.gold else NeonUi.cyan
                        NeonUi.round(c, r, 12f, Color.rgb(10, 20, 36), accent, if (locked) 1f else 1.6f, p, if (!locked && lvl == unlocked) (accent and 0x00FFFFFF or 0x66000000) else 0)
                        NeonUi.label(c, if (locked) "🔒" else lvl.toString(), r.centerX(), r.centerY() + (if (locked) 6f else 2f), if (locked) 16f else 16f, if (locked) Color.rgb(100, 116, 139) else NeonUi.text, NeonUi.black, Paint.Align.CENTER, 0f, p)
                        if (!locked) NeonUi.label(c, "★".repeat(stars).padEnd(3, '·'), r.centerX(), r.bottom - 6f, 9f, if (stars > 0) NeonUi.gold else Color.rgb(71, 85, 105), NeonUi.bold, Paint.Align.CENTER, 0f, p)
                        if (!locked) hits.add(Hit(RectF(r.left, maxOf(r.top, top), r.right, r.bottom), lvl))
                    }
                    if (col == 4) y += size + gap
                }
            }
            y += 4f
        }
        maxScroll = max(0f, y + scroll - lh + 10f)
        c.restore()
        c.restore()
    }

    private var downX = 0f; private var downY = 0f; private var moved = false; private var start = 0f
    override fun onTouchEvent(e: MotionEvent): Boolean {
        when (e.actionMasked) {
            MotionEvent.ACTION_DOWN -> { downX = e.x; downY = e.y; moved = false; start = scroll }
            MotionEvent.ACTION_MOVE -> {
                if (abs(e.y - downY) > 12f) moved = true
                if (moved) { scroll = (start - (e.y - downY) / scale).coerceIn(0f, maxScroll); invalidate() }
            }
            MotionEvent.ACTION_UP -> if (!moved) {
                val h = hits.lastOrNull { it.r.contains(e.x / scale, e.y / scale) }
                if (h != null) { if (h.level < 0) onClose() else onPick(h.level) }
            }
        }
        return true
    }
}

/** Story progress: stars per level (0..3). A level is unlocked once the previous one has at least one star. */
object StoryStore {
    private fun p(c: Context) = c.getSharedPreferences("neon_story", Context.MODE_PRIVATE)
    fun stars(c: Context, level: Int) = p(c).getInt("stars_$level", 0)
    fun unlocked(c: Context): Int { var n = 1; while (n < 200 && stars(c, n) > 0) n++; return n }
    fun record(c: Context, level: Int, stars: Int) { if (stars > stars(c, level)) p(c).edit().putInt("stars_$level", stars).apply() }
}
