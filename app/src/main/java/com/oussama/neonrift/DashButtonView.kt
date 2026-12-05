package com.oussama.neonrift

import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.Path
import android.graphics.RadialGradient
import android.graphics.RectF
import android.graphics.Shader
import android.graphics.Typeface
import android.view.View

/** dash.js HUD button (#dashBtn in base.css): cooldown ring, chevron icon, seconds left, ready flash. Units: 68 = the CSS box. */
class DashButtonView(context: Context) : View(context) {
    private var cd = 0f
    private var flashFrom = 0L
    private val p = Paint(Paint.ANTI_ALIAS_FLAG)

    fun setCooldown(seconds: Float) {
        if (cd > 0f && seconds <= 0f) flashFrom = System.currentTimeMillis()
        if (cd != seconds) { cd = seconds; invalidate() }
    }

    override fun onDraw(c: Canvas) {
        val ready = cd <= 0f
        val cyan = Color.rgb(82, 247, 255)
        c.save(); c.scale(width / 68f, height / 68f)
        // ring: track + progress (flashes in from 128% when it becomes ready)
        val t = ((System.currentTimeMillis() - flashFrom) / 450f).coerceIn(0f, 1f)
        val ease = 1f - (1f - t) * (1f - t)
        c.save()
        if (t < 1f) { val s = 1.28f - .28f * ease; c.scale(s, s, 34f, 34f); postInvalidateOnAnimation() }
        val ring = RectF(34f - 30.6f, 34f - 30.6f, 34f + 30.6f, 34f + 30.6f)
        p.reset(); p.isAntiAlias = true; p.style = Paint.Style.FILL; p.color = Color.argb(235, 5, 8, 20)
        c.drawOval(ring, p)
        p.style = Paint.Style.STROKE; p.strokeWidth = 3.4f; p.color = Color.rgb(26, 37, 64)
        c.drawOval(ring, p)
        p.strokeWidth = 3.74f; p.strokeCap = Paint.Cap.ROUND; p.color = cyan
        if (t < 1f) p.alpha = (255 * (.55f + .45f * ease)).toInt()
        c.drawArc(ring, -90f, 360f * (1f - cd / 10f).coerceIn(0f, 1f), false, p)
        c.restore()
        // core
        p.reset(); p.isAntiAlias = true
        p.shader = RadialGradient(26.5f, 23f, 40f, intArrayOf(Color.rgb(22, 48, 90), Color.rgb(10, 21, 48), Color.rgb(5, 8, 20)), floatArrayOf(0f, .55f, 1f), Shader.TileMode.CLAMP)
        if (ready) p.setShadowLayer(9f, 0f, 0f, Color.argb(102, 82, 247, 255))
        c.drawCircle(34f, 34f, 25f, p)
        p.reset(); p.isAntiAlias = true; p.style = Paint.Style.STROKE; p.strokeWidth = 2f; p.color = if (ready) Color.argb(204, 82, 247, 255) else Color.argb(68, 82, 247, 255)
        c.drawCircle(34f, 34f, 24f, p)
        // icon (24-unit SVG drawn at 30)
        c.save(); c.translate(19f, 19f); c.scale(1.25f, 1.25f)
        p.strokeWidth = 2.6f; p.strokeCap = Paint.Cap.ROUND; p.strokeJoin = Paint.Join.ROUND
        p.color = if (ready) cyan else Color.rgb(127, 139, 171)
        val a = if (ready) 1f else .18f
        p.alpha = (255 * a).toInt(); c.drawPath(Path().apply { moveTo(4f, 6f); lineTo(10f, 12f); lineTo(4f, 18f) }, p)
        p.alpha = (191 * a).toInt(); c.drawPath(Path().apply { moveTo(11f, 6f); lineTo(17f, 12f); lineTo(11f, 18f) }, p)
        p.alpha = (115 * a).toInt(); c.drawLine(20f, 7f, 20f, 17f, p)
        c.restore()
        if (!ready) {
            p.reset(); p.isAntiAlias = true; p.textSize = 19f; p.textAlign = Paint.Align.CENTER; p.color = Color.rgb(255, 209, 102)
            p.typeface = Typeface.create(Typeface.MONOSPACE, Typeface.BOLD); p.setShadowLayer(4f, 0f, 0f, Color.BLACK)
            c.drawText(Math.ceil(cd.toDouble()).toInt().toString(), 34f, 40.5f, p)
        }
        c.restore()
    }
}
