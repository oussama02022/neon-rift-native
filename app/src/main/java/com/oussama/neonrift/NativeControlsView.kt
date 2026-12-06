package com.oussama.neonrift

import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.RectF
import android.view.MotionEvent
import android.view.View

/** Touch controls help (original controlsHelp.js, phone map): what each on-screen control does. */
class NativeControlsView(context: Context, private val language: String, private val onClose: () -> Unit) : View(context) {
    private val p = Paint()
    private val rtl get() = language == "ar"
    private var scale = 1f
    private val closeR = RectF()
    private fun s(k: String) = ControlsStrings.t(language, k)
    private fun mx(l: Float, w: Float) = if (rtl) 360f - l - w else l
    private val rows = listOf(
        "ctl_move" to "ctl_joy", "ctl_fire" to "ctl_t_fire", "ctl_nuke" to "ctl_t_nuke",
        "ctl_dash" to "ctl_t_dash", "ctl_weapon" to "ctl_t_weapon", "" to "ctl_t_icons")

    override fun onDraw(c: Canvas) {
        val w = width.toFloat(); val h = height.toFloat()
        scale = w / 360f; val lh = h / scale
        c.save(); c.scale(scale, scale)
        NeonUi.backdrop(c, 360f, lh, System.nanoTime() / 1e9f, p)
        closeR.set(mx(20f, 40f), 24f, mx(20f, 40f) + 40f, 64f)
        NeonUi.round(c, closeR, 20f, Color.rgb(12, 20, 40), NeonUi.border, 1.2f, p)
        p.reset(); p.isAntiAlias = true; p.style = Paint.Style.STROKE; p.strokeWidth = 2.2f; p.strokeCap = Paint.Cap.ROUND; p.color = NeonUi.text
        c.drawLine(closeR.centerX() - 6f, closeR.centerY() - 6f, closeR.centerX() + 6f, closeR.centerY() + 6f, p)
        c.drawLine(closeR.centerX() + 6f, closeR.centerY() - 6f, closeR.centerX() - 6f, closeR.centerY() + 6f, p)
        NeonUi.gradientTitle(c, s("ctl_title"), 180f, 52f, 22f, .06f, p)
        val al = if (rtl) Paint.Align.RIGHT else Paint.Align.LEFT
        var y = 88f
        for ((k, d) in rows) {
            val r = RectF(16f, y, 344f, y + 70f)
            NeonUi.round(c, r, 14f, Color.rgb(10, 20, 36), Color.rgb(28, 40, 62), 1f, p)
            val x = if (rtl) r.right - 14f else r.left + 14f
            val title = if (k.isEmpty()) s("ctl_pause") + " / " + s("ctl_stats") + " / " + s("ctl_settings") else s(k)
            NeonUi.label(c, title, x, r.top + 26f, 14f, NeonUi.cyan, NeonUi.black, al, 0f, p)
            NeonUi.label(c, s(d), x, r.top + 48f, 11.5f, Color.rgb(174, 185, 213), NeonUi.bold, al, 0f, p)
            y += 78f
        }
        c.restore()
    }

    override fun onTouchEvent(e: MotionEvent): Boolean {
        if (e.actionMasked == MotionEvent.ACTION_UP && closeR.contains(e.x / scale, e.y / scale)) UiSound.closeThen(onClose)
        return true
    }
}
