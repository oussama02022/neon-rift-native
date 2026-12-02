package com.oussama.neonrift

import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.RectF
import android.view.View

/** Non-interactive in-game HUD: XP bar across the top, HP bar, level / wave / kills chips (stats() layout: level,xp,xpNext,wave,hp,maxHp,...,kills). */
class InGameHudView(context: Context, private val language: String) : View(context) {
    private val d = resources.displayMetrics.density
    private val p = Paint()
    private var s = FloatArray(12)
    private val rtl get() = language == "ar"

    init { isClickable = false; isFocusable = false }

    fun update(stats: FloatArray) { if (stats.size >= 9) { s = stats; invalidate() } }

    private fun chip(c: Canvas, t: String, r: RectF, col: Int) {
        NeonUi.round(c, r, 9f, Color.argb(190, 8, 14, 30), col and 0x00FFFFFF or 0x88000000.toInt(), 1f, p)
        NeonUi.label(c, t, r.centerX(), r.centerY() + 4.5f, 12f, col, NeonUi.black, Paint.Align.CENTER, .04f, p)
    }

    override fun onDraw(c: Canvas) {
        val w = width / d
        c.save(); c.scale(d, d)
        // XP bar (very top)
        val xp = if (s[2] > 0) (s[1] / s[2]).coerceIn(0f, 1f) else 0f
        p.reset(); p.color = Color.argb(150, 10, 20, 40); c.drawRect(0f, 0f, w, 5f, p)
        p.reset(); p.color = NeonUi.cyan
        if (rtl) c.drawRect(w * (1 - xp), 0f, w, 5f, p) else c.drawRect(0f, 0f, w * xp, 5f, p)
        // HP bar (centered)
        val hp = if (s[5] > 0) (s[4] / s[5]).coerceIn(0f, 1f) else 0f
        val bw = 150f; val bl = (w - bw) / 2f
        val bar = RectF(bl, 14f, bl + bw, 24f)
        NeonUi.round(c, bar, 5f, Color.argb(190, 8, 14, 30), Color.rgb(60, 30, 45), 1f, p)
        val col = if (hp > .5f) Color.rgb(77, 255, 184) else if (hp > .25f) NeonUi.gold else Color.rgb(255, 80, 100)
        p.reset(); p.isAntiAlias = true; p.color = col
        val fr = RectF(bar.left + 1.5f, bar.top + 1.5f, bar.left + 1.5f + (bw - 3f) * hp, bar.bottom - 1.5f)
        if (rtl) { fr.left = bar.right - 1.5f - (bw - 3f) * hp; fr.right = bar.right - 1.5f }
        c.drawRoundRect(fr, 3f, 3f, p)
        NeonUi.label(c, "${s[4].toInt()}/${s[5].toInt()}", w / 2f, 40f, 10.5f, NeonUi.text, NeonUi.mono, Paint.Align.CENTER, 0f, p)
        // chips at the right (left holds the pause buttons)
        val ar = language == "ar"
        val cw = 74f; val x = w - 12f - cw
        chip(c, (if (ar) "م " else "LV ") + s[0].toInt(), RectF(x, 14f, x + cw, 34f), NeonUi.cyan)
        chip(c, (if (ar) "موجة " else "WAVE ") + s[3].toInt(), RectF(x, 38f, x + cw, 58f), NeonUi.gold)
        chip(c, "☠ " + s[8].toInt(), RectF(x, 62f, x + cw, 82f), NeonUi.pink)
        c.restore()
    }
}
