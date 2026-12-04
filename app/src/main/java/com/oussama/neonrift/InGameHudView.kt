package com.oussama.neonrift

import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.RectF
import android.graphics.Shader
import android.view.View

/** Non-interactive in-game HUD: XP bar across the top, HP bar, level / wave / kills chips (stats() layout: level,xp,xpNext,wave,hp,maxHp,...,kills). */
class InGameHudView(context: Context, private val language: String) : View(context) {
    private val d = resources.displayMetrics.density
    private val p = Paint()
    private var s = FloatArray(12)
    private val rtl get() = language == "ar"

    init { isClickable = false; isFocusable = false }

    private var boss: FloatArray? = null
    fun update(stats: FloatArray, bossInfo: FloatArray? = null) { if (stats.size >= 9) { s = stats; boss = bossInfo; invalidate() } }

    private fun bar(c: Canvas, x: Float, y: Float, w: Float, f: Float, col: Int, rtlFill: Boolean = false) {
        p.reset(); p.isAntiAlias = true; p.color = Color.argb(31, 255, 255, 255)
        c.drawRoundRect(RectF(x, y, x + w, y + 3f), 2f, 2f, p)
        p.color = col
        val fw = w * f.coerceIn(0f, 1f)
        if (fw > 0) c.drawRoundRect(if (rtlFill) RectF(x + w - fw, y, x + w, y + 3f) else RectF(x, y, x + fw, y + 3f), 2f, 2f, p)
    }

    override fun onDraw(c: Canvas) {
        val w = width / d
        c.save(); c.scale(d, d)
        p.reset(); p.shader = android.graphics.LinearGradient(0f, 0f, 0f, 44f, Color.argb(168, 3, 7, 18), Color.argb(0, 3, 7, 18), Shader.TileMode.CLAMP)
        c.drawRect(0f, 0f, w, 44f, p); p.shader = null
        val ar = language == "ar"
        val hp = if (s[5] > 0) (s[4] / s[5]).coerceIn(0f, 1f) else 0f
        val xp = if (s[2] > 0) (s[1] / s[2]).coerceIn(0f, 1f) else 0f
        val colW = 104f
        val red = if (hp > .5f) Color.rgb(255, 107, 107) else Color.rgb(255, 60, 80)
        // HP (left)
        val x0 = 10f
        NeonUi.label(c, "HP", x0, 20f, 9f, Color.rgb(160, 175, 200), NeonUi.black, Paint.Align.LEFT, .06f, p)
        NeonUi.label(c, "${s[4].toInt()}/${s[5].toInt()}", x0 + colW, 20f, 11f, Color.WHITE, NeonUi.black, Paint.Align.RIGHT, 0f, p)
        bar(c, x0, 25f, colW, hp, red)
        // WAVE + XP (center)
        val wave = (if (ar) "موجة " else "WAVE ") + s[3].toInt()
        NeonUi.label(c, wave, w / 2f - 6f, 22f, 12f, NeonUi.cyan, NeonUi.black, Paint.Align.RIGHT, .08f, p)
        NeonUi.label(c, "${s[1].toInt()} XP", w / 2f + 1f, 22f, 10f, NeonUi.gold, NeonUi.black, Paint.Align.LEFT, 0f, p)
        // LEVEL (right)
        val x1 = w - 10f - colW
        NeonUi.label(c, (if (ar) "المستوى" else "LEVEL"), x1 + colW, 20f, 9f, Color.rgb(160, 175, 200), NeonUi.black, Paint.Align.RIGHT, .06f, p)
        NeonUi.label(c, "${s[0].toInt()}", x1 + colW - 46f, 20f, 12f, Color.WHITE, NeonUi.black, Paint.Align.RIGHT, 0f, p)
        bar(c, x1, 25f, colW, xp, NeonUi.cyan)
        // enemy-count pill (right, under bar)
        val r = RectF(w - 10f - 56f, 62f, w - 10f, 80f)
        NeonUi.round(c, r, 9f, Color.argb(128, 5, 8, 20), Color.argb(150, 255, 107, 134), 1f, p)
        NeonUi.label(c, "☠ " + s[8].toInt(), r.centerX(), r.centerY() + 4f, 11f, Color.rgb(255, 107, 134), NeonUi.black, Paint.Align.CENTER, 0f, p)
        val b = boss
        if (b != null && b.size >= 3 && b[0] > 0.5f && b[2] > 0f) {
            val bw = w - 80f; val bx = 40f; val by = 50f
            p.reset(); p.isAntiAlias = true; p.color = Color.argb(150, 20, 4, 10)
            c.drawRoundRect(RectF(bx - 1f, by - 1f, bx + bw + 1f, by + 9f), 5f, 5f, p)
            p.shader = android.graphics.LinearGradient(bx, 0f, bx + bw, 0f, Color.rgb(255, 77, 109), Color.rgb(255, 159, 67), Shader.TileMode.CLAMP)
            c.drawRoundRect(RectF(bx, by, bx + bw * (b[1] / b[2]).coerceIn(0f, 1f), by + 8f), 4f, 4f, p); p.shader = null
            NeonUi.label(c, "👑 BOSS", w / 2f, by + 22f, 10f, Color.rgb(255, 120, 140), NeonUi.black, Paint.Align.CENTER, .1f, p)
        }
        c.restore()
    }
}
