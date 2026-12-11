package com.oussama.neonrift

import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.RadialGradient
import android.graphics.RectF
import android.graphics.Shader
import android.view.View
import kotlin.math.sin

/** Owner: the weapon-switch button. Dark disc, a segmented ring that IS the ammo gauge (one segment per charge), the neon weapon icon in its colour and the count below. */
class WeaponSwitchView(context: Context) : View(context) {
    private var icon = "🔫"
    private var color = Color.rgb(82, 247, 255)
    private var charges = 0
    private var max = 0
    private var inHand = false
    private val p = Paint(Paint.ANTI_ALIAS_FLAG)

    fun set(icon: String, color: Int, charges: Int, max: Int, inHand: Boolean) {
        if (this.icon == icon && this.color == color && this.charges == charges && this.max == max && this.inHand == inHand) return
        this.icon = icon; this.color = color; this.charges = charges; this.max = max; this.inHand = inHand; invalidate()
    }

    override fun onDraw(c: Canvas) {
        val s = width / 56f
        c.save(); c.scale(s, s)
        val accent = if (inHand) color else Color.rgb(82, 247, 255)
        p.reset(); p.isAntiAlias = true
        p.shader = RadialGradient(22f, 19f, 38f, intArrayOf(Color.rgb(16, 30, 54), Color.rgb(5, 8, 18), Color.rgb(2, 3, 8)), floatArrayOf(0f, .55f, 1f), Shader.TileMode.CLAMP)
        if (inHand) p.setShadowLayer(8f, 0f, 0f, Color.argb(110, Color.red(accent), Color.green(accent), Color.blue(accent)))
        c.drawCircle(28f, 28f, 24f, p)
        p.reset(); p.isAntiAlias = true
        val ring = RectF(5f, 5f, 51f, 51f)
        p.style = Paint.Style.STROKE; p.strokeWidth = 3f; p.strokeCap = Paint.Cap.BUTT
        val n = max.coerceIn(1, 14)
        val gap = if (n > 1) 7f else 0f
        val seg = (360f - gap * n) / n
        val full = if (max > 14) (charges.toFloat() / max * n) else charges.toFloat()
        for (i in 0 until n) {
            val on = i + 1 <= full + .001f
            p.color = if (on) accent else Color.argb(70, 120, 140, 180)
            c.drawArc(ring, -90f + gap / 2 + i * (seg + gap), seg, false, p)
        }
        p.reset(); p.isAntiAlias = true
        EmojiIcons.draw(c, icon, 28f, 23f, 21f, p, accent)
        p.reset(); p.isAntiAlias = true; p.textAlign = Paint.Align.CENTER; p.isFakeBoldText = true; p.textSize = 11f
        p.color = if (charges <= 0) Color.rgb(255, 120, 130) else Color.WHITE
        c.drawText(if (max > 0) "$charges" else "", 28f, 44.5f, p)
        c.restore()
    }
}

/** Owner: the nuke button. Disc with the original neon nuke icon, a charge ring (fills with the nuke meter) and a count badge; pulses red when a nuke is ready. */
class NukeButtonView(context: Context) : View(context) {
    private var count = 0
    private var pct = 0
    private val p = Paint(Paint.ANTI_ALIAS_FLAG)
    private val red = Color.rgb(255, 80, 96)
    private val orange = Color.rgb(255, 159, 67)

    fun set(count: Int, pct: Int) {
        if (this.count != count || this.pct != pct) { this.count = count; this.pct = pct; invalidate() }
        if (count > 0) postInvalidateOnAnimation()
    }

    override fun onDraw(c: Canvas) {
        val s = width / 72f
        c.save(); c.scale(s, s)
        val ready = count > 0
        val pulse = if (ready) .5f + .5f * sin(System.currentTimeMillis() / 260.0).toFloat() else 0f
        p.reset(); p.isAntiAlias = true
        p.shader = RadialGradient(28f, 24f, 50f, intArrayOf(Color.rgb(46, 14, 22), Color.rgb(14, 5, 10), Color.rgb(3, 2, 5)), floatArrayOf(0f, .55f, 1f), Shader.TileMode.CLAMP)
        if (ready) p.setShadowLayer(10f + 6f * pulse, 0f, 0f, Color.argb((90 + 90 * pulse).toInt(), 255, 80, 96))
        c.drawCircle(36f, 36f, 31f, p)
        p.reset(); p.isAntiAlias = true
        val ring = RectF(36f - 30f, 36f - 30f, 36f + 30f, 36f + 30f)
        p.style = Paint.Style.STROKE; p.strokeWidth = 4f; p.strokeCap = Paint.Cap.ROUND
        p.color = Color.argb(80, 255, 120, 130); c.drawCircle(36f, 36f, 30f, p)
        p.color = if (ready) red else orange
        c.drawArc(ring, -90f, 360f * (if (ready) 1f else pct / 100f).coerceIn(0f, 1f), false, p)
        p.reset(); p.isAntiAlias = true
        NeonIcons.draw(c, "nuke", 36f, 34f, 34f, if (ready) Color.rgb(255, 120, 130) else Color.argb(150, 255, 180, 120), p)
        if (ready) {
            p.reset(); p.isAntiAlias = true; p.color = red; c.drawCircle(57f, 15f, 11f, p)
            p.color = Color.WHITE; p.textAlign = Paint.Align.CENTER; p.isFakeBoldText = true; p.textSize = 14f
            c.drawText("$count", 57f, 20f, p)
        } else {
            p.reset(); p.isAntiAlias = true; p.textAlign = Paint.Align.CENTER; p.isFakeBoldText = true; p.textSize = 12f; p.color = Color.rgb(255, 209, 102)
            c.drawText("$pct%", 36f, 58f, p)
        }
        c.restore()
    }
}
