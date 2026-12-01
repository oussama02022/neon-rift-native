package com.oussama.neonrift

import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.LinearGradient
import android.graphics.Paint
import android.graphics.RectF
import android.graphics.Shader
import android.graphics.Typeface
import android.view.View

/** Top bar like the original: HP, wave, XP, level and enemies left. Drawn with Android's Canvas. */
class HudView(context: Context, private val arabic: Boolean) : View(context) {
    private val d = resources.displayMetrics.density
    private val paint = Paint(Paint.ANTI_ALIAS_FLAG)
    private var hp = 100; private var maxHp = 100; private var wave = 1
    private var xp = 0; private var xpNext = 80; private var level = 1
    private var left = 0; private var total = 0

    init { isClickable = false }

    /** [state] is the array from nativeState(); entries 9..15 are the HUD values. */
    fun set(s: IntArray) {
        if (s.size < 16) return
        val changed = hp != s[9] || maxHp != s[10] || wave != s[11] || xp != s[12] || xpNext != s[13] || level != s[8] || left != s[14] || total != s[15]
        hp = s[9]; maxHp = s[10]; wave = s[11]; xp = s[12]; xpNext = s[13]; level = s[8]; left = s[14]; total = s[15]
        if (changed) invalidate()
    }

    private fun text(c: Canvas, s: String, x: Float, y: Float, sizeDp: Float, color: Int, bold: Boolean, align: Paint.Align) {
        paint.shader = null
        paint.style = Paint.Style.FILL
        paint.color = color
        paint.textSize = sizeDp * d
        paint.typeface = if (bold) Typeface.DEFAULT_BOLD else Typeface.DEFAULT
        paint.textAlign = align
        c.drawText(s, x * d, y * d, paint)
    }

    private fun bar(c: Canvas, x: Float, y: Float, w: Float, frac: Float, from: Int, to: Int) {
        paint.shader = null
        paint.style = Paint.Style.FILL
        paint.color = Color.argb(70, 120, 140, 180)
        c.drawRoundRect(RectF(x * d, y * d, (x + w) * d, (y + 3) * d), 2 * d, 2 * d, paint)
        val f = frac.coerceIn(0f, 1f)
        if (f <= 0f) return
        paint.shader = LinearGradient(x * d, 0f, (x + w) * d, 0f, from, to, Shader.TileMode.CLAMP)
        c.drawRoundRect(RectF(x * d, y * d, (x + w * f) * d, (y + 3) * d), 2 * d, 2 * d, paint)
        paint.shader = null
    }

    override fun onDraw(c: Canvas) {
        val w = width / d
        val top = 14f
        val gray = Color.argb(200, 130, 145, 170)
        // HP, left
        text(c, if (arabic) "الصحة" else "HP", 10f, top, 11f, gray, true, Paint.Align.LEFT)
        text(c, "$hp/$maxHp", 116f, top, 14f, Color.WHITE, true, Paint.Align.RIGHT)
        bar(c, 10f, top + 6, 106f, hp / maxHp.coerceAtLeast(1).toFloat(), Color.rgb(255, 70, 110), Color.rgb(255, 140, 70))
        // Wave and XP, centre
        val cx = w / 2
        text(c, (if (arabic) "الموجة " else "WAVE ") + wave, cx - 6, top + 6, 18f, Color.rgb(82, 247, 255), true, Paint.Align.RIGHT)
        text(c, "/200", cx - 5, top + 6, 11f, Color.argb(180, 60, 160, 190), false, Paint.Align.LEFT)
        text(c, "$xp XP", cx + 28, top + 6, 13f, Color.rgb(255, 205, 90), true, Paint.Align.LEFT)
        // Level, right
        text(c, "$level", w - 116, top, 15f, Color.rgb(170, 140, 255), true, Paint.Align.LEFT)
        text(c, if (arabic) "المستوى" else "LEVEL", w - 10, top, 11f, gray, true, Paint.Align.RIGHT)
        bar(c, w - 116, top + 6, 106f, xp / xpNext.coerceAtLeast(1).toFloat(), Color.rgb(170, 140, 255), Color.rgb(82, 247, 255))
        // Enemies left, pill on the right
        val pill = RectF((w - 82) * d, 36 * d, (w - 8) * d, 58 * d)
        paint.shader = null
        paint.style = Paint.Style.FILL
        paint.color = Color.argb(120, 40, 10, 30)
        c.drawRoundRect(pill, 11 * d, 11 * d, paint)
        paint.style = Paint.Style.STROKE
        paint.strokeWidth = d
        paint.color = Color.argb(150, 255, 70, 110)
        c.drawRoundRect(pill, 11 * d, 11 * d, paint)
        text(c, "☠", w - 70, 52f, 13f, Color.argb(220, 255, 70, 110), false, Paint.Align.LEFT)
        text(c, "$left / $total", w - 14, 52f, 14f, Color.WHITE, true, Paint.Align.RIGHT)
    }
}
