package com.oussama.neonrift

import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.RectF
import android.view.View

/** Short centered announcement (wave events, meteor shower): icon + title + optional subtitle; fades in/out over [DURATION] ms. */
class BannerView(context: Context) : View(context) {
    private val d = resources.displayMetrics.density
    private val p = Paint(Paint.ANTI_ALIAS_FLAG)
    private var title = ""; private var sub = ""; private var color = Color.WHITE; private var until = 0L; private var from = 0L; private var high = false
    init { isClickable = false; isFocusable = false }
    companion object { const val DURATION = 2600L }

    fun show(title: String, sub: String, color: Int, upperMiddle: Boolean = false) {
        this.high = upperMiddle; this.title = title; this.sub = sub; this.color = color
        from = System.currentTimeMillis(); until = from + DURATION; invalidate()
    }

    override fun onDraw(c: Canvas) {
        val now = System.currentTimeMillis()
        if (now >= until) return
        val t = (now - from).toFloat()
        val a = when { t < 250f -> t / 250f; t > DURATION - 500f -> (DURATION - t) / 500f; else -> 1f }.coerceIn(0f, 1f)
        val w = width / d
        c.save(); c.scale(d, d)
        val y = (if (high) height / d * .3f else 130f) - (1f - a) * 10f
        val box = RectF(24f, y - 34f, w - 24f, y + (if (sub.isEmpty()) 14f else 36f))
        NeonUi.round(c, box, 16f, Color.argb((a * 190).toInt(), 5, 8, 20), Color.argb((a * 200).toInt(), Color.red(color), Color.green(color), Color.blue(color)), 1.5f, p)
        NeonUi.label(c, title, w / 2f, y + 2f, 20f, Color.argb((a * 255).toInt(), Color.red(color), Color.green(color), Color.blue(color)), NeonUi.black, Paint.Align.CENTER, .04f, p)
        if (sub.isNotEmpty()) NeonUi.label(c, sub, w / 2f, y + 24f, 11f, Color.argb((a * 255).toInt(), 190, 200, 225), NeonUi.bold, Paint.Align.CENTER, 0f, p)
        c.restore()
        postInvalidateOnAnimation()
    }
}
