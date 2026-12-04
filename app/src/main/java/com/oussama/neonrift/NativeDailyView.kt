package com.oussama.neonrift

import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.RectF
import android.view.MotionEvent
import android.view.View
import kotlin.math.roundToInt

/** Daily rewards: 28-day cycle, 24h cooldown, streak bonus +3%/day (max 30%) as in js/ui/daily.js. Shown amounts are half of the listed shards, as in the original. */
object DailyStore {
    private fun p(c: Context) = c.getSharedPreferences("neon_daily", Context.MODE_PRIVATE)
    private val base = intArrayOf(20, 35, 55, 80, 120, 180, 300)
    private val mult = doubleArrayOf(1.0, 1.5, 2.0, 2.5)
    private val colors = arrayOf(
        intArrayOf(0x52f7ff, 0x52f7ff, 0x4dffb8, 0x4dffb8, 0x9b6cff, 0x9b6cff, 0xffd166),
        intArrayOf(0x52f7ff, 0x4dffb8, 0x4dffb8, 0x9b6cff, 0x9b6cff, 0xc77dff, 0xffd166),
        intArrayOf(0x4dffb8, 0x4dffb8, 0x9b6cff, 0x9b6cff, 0xc77dff, 0xc77dff, 0xffd166),
        intArrayOf(0x9b6cff, 0x9b6cff, 0xc77dff, 0xc77dff, 0xff7ac8, 0xff7ac8, 0xffd166))

    fun reward(day: Int): Int {
        val w = (day - 1) / 7; val d = (day - 1) % 7
        var s = if (w == 0) base[d] else ((base[d] * mult[w] / 2).roundToInt() * 2)
        if (day == 28) s = 1100
        return s / 2
    }
    fun color(day: Int) = 0xFF000000.toInt() or colors[(day - 1) / 7][(day - 1) % 7]
    fun currentDay(c: Context) = p(c).getInt("day", 1)
    fun streak(c: Context) = p(c).getInt("streak", 0)
    private fun last(c: Context) = p(c).getLong("last", 0L)
    fun msLeft(c: Context): Long = if (last(c) == 0L) 0L else (last(c) + 24L * 3600_000L - SecurityGuard.trustedNow(c)).coerceAtLeast(0L)
    fun available(c: Context) = msLeft(c) == 0L
    fun nextStreak(c: Context): Int { val l = last(c); return if (l == 0L || SecurityGuard.trustedNow(c) - l >= 48L * 3600_000L) 1 else streak(c) + 1 }
    fun bonusPct(streak: Int) = minOf(0.30, maxOf(0, streak - 1) * 0.03)

    /** Returns shards granted, or 0 when not available. */
    fun claim(c: Context): Int {
        if (!available(c)) return 0
        val day = currentDay(c); val st = nextStreak(c)
        val give = Math.round(reward(day) * (1 + bonusPct(st))).toInt()
        MetaStore.addShards(c, give)
        p(c).edit().putLong("last", SecurityGuard.trustedNow(c)).putInt("streak", st).putInt("day", if (day >= 28) 1 else day + 1).apply()
        return give
    }
}

class NativeDailyView(context: Context, private val language: String, private val onClose: () -> Unit) : View(context) {
    private val p = Paint()
    private val rtl get() = language == "ar"
    private var scale = 1f
    private var toast = ""; private var toastUntil = 0L
    private val closeHit = RectF(); private val claimHit = RectF()
    private fun s(k: String) = DailyStrings.t(language, k)
    private fun mx(l: Float, w: Float) = if (rtl) 360f - l - w else l

    override fun onDraw(c: Canvas) {
        val w = width.toFloat(); val h = height.toFloat()
        scale = w / 360f; val lh = h / scale
        c.save(); c.scale(scale, scale)
        NeonUi.backdrop(c, 360f, lh, System.nanoTime() / 1e9f, p)
        val ctx = context
        closeHit.set(mx(20f, 40f), 24f, mx(20f, 40f) + 40f, 64f)
        NeonUi.round(c, closeHit, 20f, Color.rgb(12, 20, 40), NeonUi.border, 1.2f, p)
        p.reset(); p.isAntiAlias = true; p.style = Paint.Style.STROKE; p.strokeWidth = 2.2f; p.strokeCap = Paint.Cap.ROUND; p.color = NeonUi.text
        c.drawLine(closeHit.centerX() - 6f, closeHit.centerY() - 6f, closeHit.centerX() + 6f, closeHit.centerY() + 6f, p)
        c.drawLine(closeHit.centerX() + 6f, closeHit.centerY() - 6f, closeHit.centerX() - 6f, closeHit.centerY() + 6f, p)
        NeonUi.gradientTitle(c, s("daily_title"), 180f, 52f, 22f, .06f, p)

        val day = DailyStore.currentDay(ctx); val avail = DailyStore.available(ctx)
        val st = if (avail) DailyStore.nextStreak(ctx) else DailyStore.streak(ctx)
        // streak line
        val bonus = (DailyStore.bonusPct(st) * 100).toInt()
        NeonUi.label(c, s("daily_streak") + ": " + st + (if (bonus > 0) "   +$bonus%" else ""), 180f, 92f, 13f, NeonUi.gold, NeonUi.bold, Paint.Align.CENTER, .04f, p)

        // 7x4 grid
        val cell = 40f; val gap = 6f; val left = (360f - (7 * cell + 6 * gap)) / 2f; var y = 112f
        for (d in 1..28) {
            val col = (d - 1) % 7; val row = (d - 1) / 7
            val x = if (rtl) left + (6 - col) * (cell + gap) else left + col * (cell + gap)
            val r = RectF(x, y + row * (cell + 14f), x + cell, y + row * (cell + 14f) + cell + 4f)
            val claimed = d < day; val today = d == day
            val accent = DailyStore.color(d)
            NeonUi.round(c, r, 10f, if (claimed) Color.rgb(14, 40, 34) else Color.rgb(10, 20, 36), if (today) accent else accent and 0x00FFFFFF or 0x55000000, if (today) 1.8f else 1f, p, if (today && avail) (accent and 0x00FFFFFF or 0x77000000) else 0)
            if (d == 28 && !claimed) EmojiIcons.draw(c, "👑", r.centerX(), r.top + 15f, 20f, p) else NeonUi.label(c, if (claimed) "✓" else DailyStore.reward(d).toString(), r.centerX(), r.top + 20f, if (claimed) 15f else 12.5f, if (claimed) Color.rgb(77, 255, 184) else NeonUi.text, NeonUi.black, Paint.Align.CENTER, 0f, p)
            NeonUi.label(c, s("daily_day_short") + " " + d, r.centerX(), r.bottom - 5f, 7.5f, Color.rgb(100, 116, 139), NeonUi.bold, Paint.Align.CENTER, 0f, p)
        }
        // claim button
        val by = y + 4 * (cell + 14f) + 14f
        claimHit.set(40f, by, 320f, by + 52f)
        NeonUi.round(c, claimHit, 18f, if (avail) Color.rgb(255, 176, 70) else Color.rgb(24, 30, 46), if (avail) Color.rgb(255, 200, 100) else NeonUi.border, 1.4f, p, if (avail) 0x66FF9F43.toInt() else 0)
        val fg = if (avail) Color.rgb(40, 20, 0) else NeonUi.slate
        if (avail) {
            val give = Math.round(DailyStore.reward(day) * (1 + DailyStore.bonusPct(st))).toInt()
            NeonUi.label(c, s("daily_claim") + "  +" + give, claimHit.centerX(), claimHit.centerY() + 7f, 20f, fg, NeonUi.black, Paint.Align.CENTER, .04f, p)
        } else {
            val ms = DailyStore.msLeft(ctx); val hh = ms / 3600_000L; val mm = ms / 60_000L % 60; val ss = ms / 1000L % 60
            NeonUi.label(c, s("daily_wait") + "  %02d:%02d:%02d".format(hh, mm, ss), claimHit.centerX(), claimHit.centerY() + 6f, 17f, fg, NeonUi.mono, Paint.Align.CENTER, 0f, p)
        }
        if (System.currentTimeMillis() < toastUntil) {
            val tr = RectF(80f, lh - 90f, 280f, lh - 54f)
            NeonUi.round(c, tr, 14f, Color.rgb(20, 28, 48), NeonUi.cyan, 1.2f, p)
            NeonUi.label(c, toast, 180f, tr.centerY() + 5f, 14f, NeonUi.text, NeonUi.bold, Paint.Align.CENTER, 0f, p)
        }
        c.restore()
        if (!avail || System.currentTimeMillis() < toastUntil) postInvalidateDelayed(500)
    }

    override fun onTouchEvent(e: MotionEvent): Boolean {
        if (e.actionMasked == MotionEvent.ACTION_UP) {
            val x = e.x / scale; val y = e.y / scale
            if (closeHit.contains(x, y)) onClose()
            else if (claimHit.contains(x, y)) {
                val g = DailyStore.claim(context)
                if (g > 0) { toast = "+$g"; toastUntil = System.currentTimeMillis() + 1800 }
                invalidate()
            }
        }
        return true
    }
}
