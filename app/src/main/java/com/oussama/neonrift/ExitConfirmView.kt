package com.oussama.neonrift

import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.RectF
import android.view.MotionEvent
import android.view.View

/** Original #exitConfirmModal (exitGame.js): warning icon, title, message, "yes, exit" / "cancel". */
class ExitConfirmView(context: Context, private val language: String, private val onYes: () -> Unit, private val onNo: () -> Unit) : View(context) {
    private val p = Paint(Paint.ANTI_ALIAS_FLAG)
    private var scale = 1f
    private var yes = RectF(); private var no = RectF(); private var panel = RectF()

    private fun wrap(t: String, maxW: Float, size: Float): List<String> {
        p.reset(); p.textSize = size; p.typeface = NeonUi.bold
        val out = ArrayList<String>(); var line = ""
        for (w in t.split(" ")) { val n = if (line.isEmpty()) w else "$line $w"; if (p.measureText(n) > maxW && line.isNotEmpty()) { out.add(line); line = w } else line = n }
        if (line.isNotEmpty()) out.add(line); return out
    }

    override fun onDraw(c: Canvas) {
        val w = width.toFloat(); val h = height.toFloat(); scale = w / 360f; val lh = h / scale
        c.save(); c.scale(scale, scale)
        p.reset(); p.color = Color.argb(220, 2, 5, 12); c.drawRect(0f, 0f, 360f, lh, p)
        val msg = wrap(ExitStrings.t(language, 1), 240f, 14f)
        val ph = 190f + msg.size * 20f
        panel = RectF(30f, (lh - ph) / 2f, 330f, (lh + ph) / 2f)
        NeonUi.round(c, panel, 22f, Color.rgb(8, 14, 30), Color.argb(150, 255, 179, 0), 1.6f, p, Color.argb(60, 255, 179, 0))
        NeonIcons.draw(c, "warning", 180f, panel.top + 44f, 52f, Color.rgb(255, 179, 0), p)
        NeonUi.label(c, ExitStrings.t(language, 0), 180f, panel.top + 96f, 19f, Color.WHITE, NeonUi.black, Paint.Align.CENTER, .04f, p)
        var y = panel.top + 124f
        for (l in msg) { NeonUi.label(c, l, 180f, y, 14f, Color.rgb(174, 185, 213), NeonUi.bold, Paint.Align.CENTER, 0f, p); y += 20f }
        val by = panel.bottom - 62f
        val bw = 124f
        val left = RectF(panel.left + 20f, by, panel.left + 20f + bw, by + 44f); val right = RectF(panel.right - 20f - bw, by, panel.right - 20f, by + 44f)
        if (language == "ar") { yes = right; no = left } else { yes = left; no = right }
        NeonUi.round(c, yes, 14f, Color.argb(60, 255, 70, 90), Color.rgb(255, 90, 110), 1.6f, p)
        NeonIcons.draw(c, "check", yes.left + 24f, yes.centerY(), 18f, Color.rgb(255, 120, 135), p)
        NeonUi.label(c, ExitStrings.t(language, 2), yes.centerX() + 10f, yes.centerY() + 5f, 13f, Color.WHITE, NeonUi.black, Paint.Align.CENTER, 0f, p)
        NeonUi.round(c, no, 14f, Color.rgb(9, 16, 32), NeonUi.cyan, 1.6f, p)
        NeonIcons.draw(c, "close", no.left + 24f, no.centerY(), 18f, NeonUi.cyan, p)
        NeonUi.label(c, ExitStrings.t(language, 3), no.centerX() + 10f, no.centerY() + 5f, 13f, Color.WHITE, NeonUi.black, Paint.Align.CENTER, 0f, p)
        c.restore()
    }

    override fun onTouchEvent(e: MotionEvent): Boolean {
        if (e.actionMasked == MotionEvent.ACTION_UP) {
            val x = e.x / scale; val y = e.y / scale
            when {
                yes.contains(x, y) -> { UiSound.click(); onYes() }
                no.contains(x, y) || !panel.contains(x, y) -> { UiSound.close(); onNo() }
            }
        }
        return true
    }
}
