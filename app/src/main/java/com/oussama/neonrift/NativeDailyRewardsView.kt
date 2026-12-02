package com.oussama.neonrift

import android.content.Context
import android.content.SharedPreferences
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.RectF
import android.graphics.Typeface
import android.view.MotionEvent
import android.view.View
import kotlin.math.max
import kotlin.math.min

/** Native 28-day login reward cycle based on the original DAILY_REWARDS / DAILY_CONFIG. */
class NativeDailyRewardsView(context: Context, private val language: String,
    private val prefs: SharedPreferences, private val onBack: () -> Unit) : View(context) {
    private val d = resources.displayMetrics.density
    private val p = Paint(Paint.ANTI_ALIAS_FLAG)
    private val rtl = language == "ar"
    private val base = intArrayOf(20, 35, 55, 80, 120, 180, 300)
    private val colors = intArrayOf(0xff52f7ff.toInt(), 0xff4dffb8.toInt(), 0xff9b6cff.toInt(), 0xffffd166.toInt())
    private var back = RectF()
    private var claim = RectF()
    private var pressed: String? = null
    private var now = System.currentTimeMillis()
    private fun dp(v: Float) = v * d
    private fun drawText(c: Canvas, s: String, x: Float, y: Float, size: Float, color: Int,
        bold: Boolean = false, align: Paint.Align = Paint.Align.LEFT) {
        p.reset(); p.isAntiAlias = true; p.color = color; p.textSize = dp(size); p.textAlign = align
        p.typeface = if (bold) Typeface.create("sans-serif-black", Typeface.BOLD) else Typeface.create("sans-serif", Typeface.NORMAL)
        c.drawText(s, x, y, p)
    }
    private fun panel(c: Canvas, r: RectF, fill: Int, edge: Int = 0xff1e293b.toInt()) {
        p.reset(); p.isAntiAlias = true; p.color = fill; c.drawRoundRect(r, dp(14f), dp(14f), p)
        p.color = edge; p.style = Paint.Style.STROKE; p.strokeWidth = dp(1f); c.drawRoundRect(r, dp(14f), dp(14f), p)
    }
    private fun reward(day: Int): Int {
        val week = (day - 1) / 7; val index = (day - 1) % 7
        val multiplier = doubleArrayOf(1.0, 1.5, 2.0, 2.5)[week]
        val configured = if (week == 0) base[index] else kotlin.math.round(base[index] * multiplier / 2.0).toInt() * 2
        return (if (day == 28) 1100 else configured) / 2
    }
    private fun rewardColor(day: Int) = colors[((day - 1) / 7 + (day - 1) % 7 / 2) % colors.size]
    private fun day() = prefs.getInt("daily_native_day", 1).coerceIn(1, 28)
    private fun lastClaim() = prefs.getLong("daily_native_last_claim", 0L)
    private fun canClaim() = lastClaim() == 0L || now - lastClaim() >= 86400000L
    private fun streakBonus() = min(30, max(0, prefs.getInt("daily_native_streak", 0) - 1) * 3)
    private fun countdown(): String {
        val sec = (86400000L - (now - lastClaim())).coerceAtLeast(0L) / 1000L
        return "%02d:%02d:%02d".format(sec / 3600, (sec % 3600) / 60, sec % 60)
    }

    override fun onDraw(c: Canvas) {
        super.onDraw(c); now = System.currentTimeMillis()
        val w = width.toFloat(); val h = height.toFloat(); val pad = dp(20f)
        c.drawColor(0xff05080f.toInt())
        drawText(c, "NEON RIFT", pad, dp(42f), 12f, 0xff52f7ff.toInt(), true)
        drawText(c, if (rtl) "المكافآت اليومية" else "DAILY REWARDS", pad, dp(82f), 25f, 0xffe0f2fe.toInt(), true)
        drawText(c, if (rtl) "سجّل دخولك لتحصل على شظايا كل يوم" else "CLAIM SHARDS EVERY DAY", pad, dp(105f), 10f, 0xff94a3b8.toInt(), true)
        val stats = RectF(pad, dp(124f), w - pad, dp(176f)); panel(c, stats, 0xff0a1226.toInt())
        drawText(c, if (rtl) "الرصيد" else "SHARDS", stats.left + dp(16f), stats.top + dp(22f), 9f, 0xff94a3b8.toInt(), true)
        drawText(c, prefs.getInt("shards", 0).toString(), stats.left + dp(16f), stats.top + dp(48f), 21f, 0xffffd166.toInt(), true)
        drawText(c, if (rtl) "السلسلة" else "STREAK", stats.right - dp(16f), stats.top + dp(22f), 9f, 0xff94a3b8.toInt(), true, Paint.Align.RIGHT)
        drawText(c, prefs.getInt("daily_native_streak", 0).toString(), stats.right - dp(16f), stats.top + dp(48f), 21f, 0xff4dffb8.toInt(), true, Paint.Align.RIGHT)

        val current = day(); val start = ((current - 1) / 7) * 7 + 1
        val top = dp(196f); val gap = dp(9f); val cardW = (w - 2f * pad - gap) / 2f; val cardH = dp(76f)
        for (i in 0..6) {
            val n = start + i; val col = i % 2; val row = i / 2
            val left = if (rtl) w - pad - cardW - col * (cardW + gap) else pad + col * (cardW + gap)
            val r = RectF(left, top + row * (cardH + gap), left + cardW, top + row * (cardH + gap) + cardH)
            val selected = n == current
            panel(c, r, if (selected) 0xff0b2634.toInt() else 0xff0a1226.toInt(),
                if (selected) 0xff52f7ff.toInt() else 0xff1e293b.toInt())
            drawText(c, if (rtl) "اليوم $n" else "DAY $n", r.left + dp(12f), r.top + dp(23f), 10f,
                if (selected) 0xff52f7ff.toInt() else 0xff94a3b8.toInt(), true)
            drawText(c, "+${reward(n)}", r.left + dp(12f), r.top + dp(52f), 19f, rewardColor(n), true)
            drawText(c, if (n < current) "✓" else if (n > current) "· · ·" else "◆",
                r.right - dp(14f), r.top + dp(25f), 12f, if (n < current) 0xff4dffb8.toInt() else rewardColor(n), true, Paint.Align.RIGHT)
        }

        val buttonY = min(h - dp(84f), top + 4 * (cardH + gap) + dp(3f))
        claim = RectF(pad, buttonY, w - pad, buttonY + dp(52f))
        val enabled = canClaim(); panel(c, claim, if (enabled) 0xff123b43.toInt() else 0xff172033.toInt(),
            if (enabled) 0xff52f7ff.toInt() else 0xff334155.toInt())
        val amount = kotlin.math.round(reward(current) * (1.0 + streakBonus() / 100.0)).toInt()
        val label = if (enabled) { if (rtl) "استلام  +$amount شظية" else "CLAIM  +$amount SHARDS" } else countdown()
        drawText(c, label, claim.centerX(), claim.centerY() + dp(5f), 15f,
            if (enabled) 0xffe0f2fe.toInt() else 0xff94a3b8.toInt(), true, Paint.Align.CENTER)
        back = RectF(pad, h - dp(64f), w - pad, h - dp(16f)); panel(c, back, 0xff0a1226.toInt(), 0xff334155.toInt())
        drawText(c, if (rtl) "العودة إلى القائمة" else "BACK TO MENU", back.centerX(),
            back.centerY() + dp(5f), 13f, 0xffe0f2fe.toInt(), true, Paint.Align.CENTER)
        postInvalidateDelayed(1000)
    }

    override fun onTouchEvent(e: MotionEvent): Boolean {
        val hit = when { back.contains(e.x, e.y) -> "back"; claim.contains(e.x, e.y) -> "claim"; else -> null }
        when (e.actionMasked) {
            MotionEvent.ACTION_DOWN -> { pressed = hit; invalidate() }
            MotionEvent.ACTION_MOVE -> if (pressed != hit) pressed = null
            MotionEvent.ACTION_UP -> {
                val action = pressed; pressed = null
                if (action != null && action == hit) {
                    if (action == "back") onBack()
                    else if (canClaim()) {
                        val current = day(); val last = lastClaim(); val old = prefs.getInt("daily_native_streak", 0)
                        val streak = if (last == 0L || now - last >= 172800000L) 1 else old + 1
                        val bonus = min(30, max(0, streak - 1) * 3)
                        val amount = kotlin.math.round(reward(current) * (1.0 + bonus / 100.0)).toInt()
                        prefs.edit().putLong("daily_native_last_claim", now).putInt("daily_native_streak", streak)
                            .putInt("daily_native_day", if (current == 28) 1 else current + 1)
                            .putInt("shards", prefs.getInt("shards", 0) + amount)
                            .putInt("daily_native_total_claimed", prefs.getInt("daily_native_total_claimed", 0) + amount).apply()
                    }
                    invalidate()
                }
            }
            MotionEvent.ACTION_CANCEL -> pressed = null
        }
        return true
    }
}
