package com.oussama.neonrift

import android.content.Context
import android.graphics.*
import android.view.MotionEvent
import android.view.View

/** Original #pgCorner (main-ui.css .menu-corner / .menu-corner-btn): two 40dp round buttons (achievements star, leaderboard trophy)
 *  at the top-right of the main menu, 8dp apart; green ring, `pg-off` (dimmer) while not signed in, 600 ms lock after a tap. */
class PgCornerView(ctx: Context, private val onAch: () -> Unit, private val onLb: () -> Unit) : View(ctx) {
    private val d = resources.displayMetrics.density
    private val p = Paint(Paint.ANTI_ALIAS_FLAG)
    private val size = 40 * d
    private val gap = 8 * d
    private var down = -1
    private var busyUntil = 0L
    override fun onMeasure(w: Int, h: Int) = setMeasuredDimension((size * 2 + gap).toInt() + 2, size.toInt() + 2)
    private fun rect(i: Int) = RectF(1f + i * (size + gap), 1f, 1f + i * (size + gap) + size, 1f + size)
    override fun onDraw(c: Canvas) {
        val on = PlayGamesBridge.signedIn
        val col = if (on) 0xFF4DFFB8.toInt() else 0xAA4DFFB8.toInt()
        for (i in 0..1) {
            val r = rect(i)
            val pressed = down == i
            val sc = if (pressed) .93f else 1f
            c.save(); c.scale(sc, sc, r.centerX(), r.centerY())
            if (on) { p.reset(); p.isAntiAlias = true; p.color = 0x334DFFB8; p.maskFilter = BlurMaskFilter(6 * d, BlurMaskFilter.Blur.OUTER); c.drawCircle(r.centerX(), r.centerY(), size / 2, p) }
            p.reset(); p.isAntiAlias = true; p.color = 0xFF03060F.toInt(); c.drawCircle(r.centerX(), r.centerY(), size / 2, p)
            p.reset(); p.isAntiAlias = true; p.style = Paint.Style.STROKE; p.strokeWidth = 1.5f * d; p.color = if (on) 0x994DFFB8.toInt() else 0x554DFFB8; c.drawCircle(r.centerX(), r.centerY(), size / 2 - .75f * d, p)
            NeonIcons.draw(c, if (i == 0) "star" else "trophy", r.centerX(), r.centerY(), 20 * d, col, p)
            c.restore()
        }
    }
    override fun onTouchEvent(e: MotionEvent): Boolean {
        val i = (0..1).firstOrNull { rect(it).contains(e.x, e.y) } ?: -1
        when (e.actionMasked) {
            MotionEvent.ACTION_DOWN -> { down = i; invalidate(); return i >= 0 }
            MotionEvent.ACTION_UP -> {
                val hit = down >= 0 && i == down; val which = down; down = -1; invalidate()
                val now = System.currentTimeMillis()
                if (hit && now > busyUntil) { busyUntil = now + 600; UiSound.open(); if (which == 0) onAch() else onLb() }
            }
            MotionEvent.ACTION_CANCEL -> { down = -1; invalidate() }
        }
        return true
    }
}
