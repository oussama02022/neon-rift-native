package com.oussama.neonrift

import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.RectF
import android.view.MotionEvent
import android.view.View

/**
 * In-game player stats panel (original #statsPanel): title, basic stat grid, temporary powers list.
 * [values] are the live player numbers; entries the core does not expose yet are null and shown as an em dash.
 */
class NativeStatsView(context: Context, private val language: String, private val values: Map<String, String>, private val onClose: () -> Unit) : View(context) {
    private val p = Paint()
    private val rtl get() = language == "ar"
    private var scale = 1f
    private val closeR = RectF()
    private fun s(k: String) = StatsStrings.t(language, k)
    private fun mx(l: Float, w: Float) = if (rtl) 360f - l - w else l
    init { isClickable = true }

    private val basic = listOf("statLvl", "statHp", "statDmg", "statRate", "statSpeed", "statMagnet", "statMulti", "statCrit", "statCritDmg", "statBullet", "statThorns", "statDuration")
    private val temps = listOf("statPierce" to "⋙", "statLife" to "♥", "statExplosive" to "✹", "statHoming" to "◉", "statRegen" to "✚", "statXp" to "✧")

    override fun onDraw(c: Canvas) {
        val w = width.toFloat(); val h = height.toFloat()
        scale = w / 360f; val lh = h / scale
        c.save(); c.scale(scale, scale)
        p.reset(); p.color = Color.argb(240, 4, 6, 14); c.drawRect(0f, 0f, 360f, lh, p)
        closeR.set(mx(20f, 40f), 24f, mx(20f, 40f) + 40f, 64f)
        NeonUi.round(c, closeR, 20f, Color.rgb(12, 20, 40), NeonUi.border, 1.2f, p)
        p.reset(); p.isAntiAlias = true; p.style = Paint.Style.STROKE; p.strokeWidth = 2.2f; p.strokeCap = Paint.Cap.ROUND; p.color = NeonUi.text
        c.drawLine(closeR.centerX() - 6f, closeR.centerY() - 6f, closeR.centerX() + 6f, closeR.centerY() + 6f, p)
        c.drawLine(closeR.centerX() + 6f, closeR.centerY() - 6f, closeR.centerX() - 6f, closeR.centerY() + 6f, p)
        NeonUi.gradientTitle(c, s("stats"), 180f, 52f, 22f, .06f, p)
        val al = if (rtl) Paint.Align.RIGHT else Paint.Align.LEFT
        NeonUi.label(c, s("secBasic"), if (rtl) 344f else 16f, 96f, 11f, NeonUi.gold, NeonUi.black, al, .08f, p)
        val bw = 160f; var y = 106f
        for ((i, k) in basic.withIndex()) {
            val col = i % 2; val row = i / 2
            val x = if (rtl) 344f - bw - col * (bw + 8f) else 16f + col * (bw + 8f)
            val r = RectF(x, y + row * 46f, x + bw, y + row * 46f + 40f)
            NeonUi.round(c, r, 10f, Color.rgb(10, 20, 36), Color.rgb(28, 40, 62), 1f, p)
            NeonUi.label(c, s(k), if (rtl) r.right - 10f else r.left + 10f, r.top + 16f, 10f, Color.rgb(122, 136, 165), NeonUi.bold, al, 0f, p)
            NeonUi.label(c, values[k] ?: "—", if (rtl) r.right - 10f else r.left + 10f, r.top + 33f, 14f, NeonUi.text, NeonUi.mono, al, 0f, p)
        }
        y += ((basic.size + 1) / 2) * 46f + 14f
        NeonIcons.draw(c, "clock", if (rtl) 336f else 24f, y - 4f, 14f, NeonUi.gold, p)
        NeonUi.label(c, s("secTemp"), if (rtl) 322f else 38f, y, 11f, NeonUi.gold, NeonUi.black, al, .08f, p)
        y += 10f
        for ((k, ic) in temps) {
            val r = RectF(16f, y, 344f, y + 30f)
            NeonUi.round(c, r, 10f, Color.rgb(10, 20, 36), Color.rgb(28, 40, 62), 1f, p)
            NeonUi.label(c, ic + "  " + s(k), if (rtl) r.right - 12f else r.left + 12f, r.centerY() + 4f, 12f, Color.rgb(174, 185, 213), NeonUi.bold, al, 0f, p)
            NeonUi.label(c, values[k] ?: "—", if (rtl) r.left + 12f else r.right - 12f, r.centerY() + 4f, 12f, NeonUi.slate, NeonUi.mono, if (rtl) Paint.Align.LEFT else Paint.Align.RIGHT, 0f, p)
            y += 36f
        }
        c.restore()
    }

    override fun onTouchEvent(e: MotionEvent): Boolean {
        if (e.actionMasked == MotionEvent.ACTION_UP && closeR.contains(e.x / scale, e.y / scale)) UiSound.closeThen(onClose)
        return true
    }
}
