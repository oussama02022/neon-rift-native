package com.oussama.neonrift

import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.Path
import android.graphics.PathEffect
import android.graphics.DashPathEffect
import android.graphics.RectF
import android.graphics.Typeface
import android.graphics.LinearGradient
import android.graphics.Shader
import android.view.View
import kotlin.math.PI
import kotlin.math.sin
import kotlin.random.Random

/**
 * Native reproduction of the original index.html loading screen and loading.js
 * particle layer. Coordinates are authored in dp to follow the original CSS.
 */
class NativeLoadingView(context: Context) : View(context) {
    private val density = resources.displayMetrics.density
    private val p = Paint(Paint.ANTI_ALIAS_FLAG)
    private val cyan = Color.rgb(82, 247, 255)
    private val purple = Color.rgb(167, 139, 250)
    private val pink = Color.rgb(236, 72, 153)
    private val particles = List(18) {
        val r = Random(it * 7919 + 37)
        Particle(
            r.nextFloat(), r.nextFloat(),
            (r.nextFloat() - .5f) * .00055f,
            (r.nextFloat() - .5f) * .00055f,
            1.2f + r.nextFloat() * 2f,
            .15f + r.nextFloat() * .5f,
            r.nextFloat() * (2f * PI.toFloat()),
            intArrayOf(cyan, purple, pink, Color.rgb(77, 255, 184))[it % 4]
        )
    }
    private var progress = 0          // displayed value (eased)
    private var target = 0f            // LoadingManager.target
    private var current = 0f           // LoadingManager.current
    private var lastTick = 0L
    /** Language code (the original shows the Arabic subtitle and a right-to-left bar for "ar"). */
    var language: String = "ar"
    private var frame = 0L
    private var lastParticle = 0L
    private data class Particle(var x: Float, var y: Float, val vx: Float, val vy: Float,
                                val radius: Float, val alpha: Float, var phase: Float, val color: Int)

    fun setProgress(value: Int) {
        target = value.coerceIn(0, 100).toFloat()  // original: setProgress sets the target; the display eases toward it
        invalidate()
    }

    private fun dp(v: Float) = v * density
    private fun centeredText(c: Canvas, value: String, y: Float, size: Float, color: Int,
                             typeface: Typeface, spacing: Float = 0f) {
        p.reset(); p.isAntiAlias = true; p.color = color; p.textSize = dp(size); p.typeface = typeface
        if (spacing == 0f) c.drawText(value, (width - p.measureText(value)) / 2f, y, p)
        else {
            val chars = value.toCharArray()
            val widths = chars.map { p.measureText(it.toString()) + dp(spacing) }
            var x = (width - widths.sum() + dp(spacing)) / 2f
            chars.forEachIndexed { i, ch -> c.drawText(ch.toString(), x, y, p); x += widths[i] }
        }
    }

    override fun onDraw(canvas: Canvas) {
        super.onDraw(canvas)
        val w = width.toFloat(); val h = height.toFloat()
        canvas.drawColor(Color.rgb(5, 8, 15))
        val nowMs = android.os.SystemClock.uptimeMillis()
        val steps = if (lastTick == 0L) 1 else ((nowMs - lastTick) / 16.7f).coerceIn(1f, 12f).toInt()
        lastTick = nowMs
        repeat(steps) {  // updateProgressDisplay at 60 fps: current += (target - current) * 0.18
            if (Math.abs(current - target) > 0.5f) current += (target - current) * 0.18f else current = target
        }
        progress = Math.round(current)
        val now = nowMs / 50f  // rotation units tuned for the original 20 FPS tick, now smooth at display rate
        val tickParticles = nowMs - lastParticle >= 50
        if (tickParticles) lastParticle = nowMs
        val tsec = nowMs / 1000f
        // background: breathing glow behind the icon + slowly scrolling perspective neon grid
        val glowR = dp(260f) * (1f + .06f * sin(tsec * 1.6f))
        p.reset(); p.isAntiAlias = true
        p.shader = android.graphics.RadialGradient(w / 2f, h * .5f - dp(100f), glowR, 0x3352F7FF, Color.TRANSPARENT, Shader.TileMode.CLAMP)
        canvas.drawCircle(w / 2f, h * .5f - dp(100f), glowR, p); p.shader = null
        p.style = Paint.Style.STROKE; p.strokeWidth = dp(1f)
        val horizon = h * .62f
        for (i in -8..8) {
            p.color = 0x14A78BFA; canvas.drawLine(w / 2f + i * dp(14f), horizon, w / 2f + i * dp(70f), h, p)
        }
        val scroll = (tsec * .35f) % 1f
        for (i in 0..9) {
            val t = (i + scroll) / 10f; val y = horizon + (h - horizon) * t * t
            p.color = ((t * 38f).toInt() shl 24) or 0x0052F7FF; canvas.drawLine(0f, y, w, y, p)
        }
        // Original loading.js: 18 softly pulsing particles, updated at 20 FPS.
        particles.forEach { q ->
            if (tickParticles) { q.x += q.vx; q.y += q.vy; q.phase += .03f }
            if (q.x < -.02f) q.x = 1.02f
            if (q.x > 1.02f) q.x = -.02f
            if (q.y < -.02f) q.y = 1.02f
            if (q.y > 1.02f) q.y = -.02f
            val a = (q.alpha * (.55f + .45f * sin(q.phase))).coerceIn(0f, .65f)
            val gr = dp(q.radius * 5f)
            p.reset(); p.isAntiAlias = true
            p.shader = android.graphics.RadialGradient(q.x * w, q.y * h, gr, (q.color and 0x00FFFFFF) or ((a * 255f * .42f).toInt() shl 24), Color.TRANSPARENT, Shader.TileMode.CLAMP)
            canvas.drawCircle(q.x * w, q.y * h, gr, p)
            p.shader = null
        }

        val cx = w / 2f
        val iconSize = dp(if (w / density <= 420f) 88f else 104f)
        val iconTop = h * .5f - dp(145f)
        val cy = iconTop + iconSize / 2f
        val s = iconSize / 100f
        canvas.save()
        canvas.translate(cx - iconSize / 2f, iconTop)
        canvas.scale(s, s)
        // Outer dotted cyan ring; original radius 47, dash 1.5 / 5.
        p.setColor(cyan); p.style = Paint.Style.STROKE; p.strokeWidth = 1f
        p.alpha = 89; p.pathEffect = DashPathEffect(floatArrayOf(1.5f, 5f), 0f)
        canvas.save(); canvas.rotate(now * .025f, 50f, 50f)
        canvas.drawCircle(50f, 50f, 47f, p); canvas.restore()
        p.pathEffect = null
        // Inner disc and the two independently rotating arc segments.
        p.style = Paint.Style.FILL; p.color = Color.rgb(10, 18, 38); canvas.drawCircle(50f, 50f, 30f, p)
        p.style = Paint.Style.STROKE; p.strokeWidth = 1f; p.color = cyan; p.alpha = 51
        canvas.drawCircle(50f, 50f, 30f, p)
        p.strokeWidth = 2.5f; p.strokeCap = Paint.Cap.ROUND; p.alpha = 255; p.color = cyan
        canvas.save(); canvas.rotate(-90f + now * .28f, 50f, 50f)
        canvas.drawArc(RectF(10f, 10f, 90f, 90f), 0f, 78f / 251.327f * 360f, false, p); canvas.restore()
        p.color = pink
        canvas.save(); canvas.rotate(75f - now * .28f, 50f, 50f)
        canvas.drawArc(RectF(10f, 10f, 90f, 90f), 0f, 58f / 251.327f * 360f, false, p); canvas.restore()
        // Original centered lightning bolt silhouette.
        p.style = Paint.Style.FILL; p.color = cyan
        p.setShadowLayer(8f, 0f, 0f, cyan)
        val bolt = Path().apply { moveTo(13f,2f); lineTo(4f,13f); lineTo(11f,13f); lineTo(10f,22f); lineTo(20f,10f); lineTo(13f,10f); close() }
        canvas.save(); canvas.translate(50f - 12f * 1.55f, 50f - 12f * 1.55f); canvas.scale(1.55f, 1.55f)
        canvas.drawPath(bolt, p); canvas.restore(); p.clearShadowLayer()
        canvas.restore()

        val small = w / density <= 420f
        val titleSize = if (small) 42f else 62f
        val titleY = iconTop + iconSize + dp(22f) + dp(titleSize * .78f)
        val bold = Typeface.create("sans-serif", Typeface.BOLD)
        p.reset(); p.isAntiAlias = true; p.typeface = bold; p.textSize = dp(titleSize); p.letterSpacing = .08f
        val neon = "NEON"; val rift = "RIFT"; val gap = dp(if (small) 10f else 14f)
        val nw = p.measureText(neon); val rw = p.measureText(rift)
        var tx = cx - (nw + gap + rw) / 2f
        p.color = cyan; p.setShadowLayer(dp(15f), 0f, 0f, 0x8852F7FF.toInt())
        canvas.drawText(neon, tx, titleY, p); p.clearShadowLayer(); tx += nw + gap
        p.shader = LinearGradient(tx, titleY - dp(titleSize), tx + rw, titleY,
            purple, pink, Shader.TileMode.CLAMP)
        canvas.drawText(rift, tx, titleY, p); p.shader = null

        val subY = titleY + dp(55f)
        p.reset(); p.isAntiAlias = true; p.color = 0xff475569.toInt(); p.strokeWidth = dp(1f)
        canvas.drawLine(cx - dp(122f), subY - dp(3f), cx - dp(79f), subY - dp(3f), p)
        canvas.drawLine(cx + dp(79f), subY - dp(3f), cx + dp(122f), subY - dp(3f), p)
        if (language == "ar") centeredText(canvas, "الساحة روغلايت", subY, 13f, 0xff64748b.toInt(), Typeface.create("sans-serif", Typeface.BOLD))
        else centeredText(canvas, "ARENA ROGUELITE", subY, 10f, 0xff64748b.toInt(),
            Typeface.create("sans-serif", Typeface.BOLD), if (small) 4f else 6f)

        val percentY = subY + dp(69f)
        centeredText(canvas, "$progress%", percentY, if (small) 26f else 30f,
            if (progress >= 100) 0xff4dffb8.toInt() else 0xfff8fafc.toInt(),
            Typeface.create("monospace", Typeface.BOLD), 2f)
        val barW = minOf(w - dp(48f), dp(392f))
        val barX = (w - barW) / 2f
        val barY = percentY + dp(21f)
        val bh = dp(6f); val rr = dp(6f)
        p.reset(); p.isAntiAlias = true; p.color = 0xff1e293b.toInt()
        canvas.drawRoundRect(barX, barY, barX + barW, barY + bh, rr, rr, p)
        val fillW = barW * progress / 100f
        val rtl = language == "ar"
        val fx0 = if (rtl) barX + barW - fillW else barX
        val fx1 = fx0 + fillW
        if (fillW > 1f) {
            p.shader = LinearGradient(barX, barY, barX + barW, barY, intArrayOf(cyan, purple, pink), null, Shader.TileMode.CLAMP)
            p.setShadowLayer(dp(8f), 0f, 0f, 0x8852F7FF.toInt())
            canvas.drawRoundRect(fx0, barY, fx1, barY + bh, rr, rr, p)
            p.clearShadowLayer(); p.shader = null
            // shimmer sweeping through the filled part
            val sx = fx0 + ((tsec * .9f) % 1f) * fillW
            p.shader = LinearGradient(sx - dp(30f), 0f, sx + dp(30f), 0f, intArrayOf(0, 0x66FFFFFF, 0), null, Shader.TileMode.CLAMP)
            canvas.save(); canvas.clipRect(fx0, barY, fx1, barY + bh)
            canvas.drawRect(sx - dp(30f), barY, sx + dp(30f), barY + bh, p); canvas.restore(); p.shader = null
            // glowing head dot
            val hx = if (rtl) fx0 else fx1
            p.color = Color.WHITE; p.setShadowLayer(dp(10f), 0f, 0f, cyan)
            canvas.drawCircle(hx, barY + bh / 2f, dp(4.5f), p); p.clearShadowLayer()
        }
        // stage text + rotating tip
        val stage = when {
            progress < 25 -> if (rtl) "تجهيز الساحة…" else "Preparing the arena…"
            progress < 55 -> if (rtl) "بناء الأعداء والبوسات…" else "Building enemies & bosses…"
            progress < 85 -> if (rtl) "تحميل المؤثرات…" else "Loading effects…"
            progress < 100 -> if (rtl) "لحظات…" else "Almost there…"
            else -> if (rtl) "جاهز!" else "Ready!"
        }
        centeredText(canvas, stage, barY + bh + dp(26f), 12f, 0xff94a3b8.toInt(), Typeface.create("sans-serif", Typeface.BOLD))
        val tips = if (rtl) arrayOf("اجمع الكرات الزرقاء لترفع مستواك", "الدرع يحميك من ضربة واحدة", "التحرك المستمر يبقيك حياً", "البوسات تظهر كل عدة موجات")
                   else arrayOf("Collect blue orbs to level up", "Shields absorb a hit", "Keep moving to stay alive", "Bosses appear every few waves")
        val ti = ((nowMs / 3000) % tips.size).toInt()
        val fade = (1f - kotlin.math.abs(((nowMs % 3000) / 3000f) * 2f - 1f) * .0f).coerceIn(0f, 1f)
        val tipA = (kotlin.math.min(1f, kotlin.math.min((nowMs % 3000) / 400f, (3000 - nowMs % 3000) / 400f)) * 255f * fade).toInt().coerceIn(0, 255)
        centeredText(canvas, tips[ti], barY + bh + dp(56f), 11f, (tipA shl 24) or 0x0064748b, Typeface.create("sans-serif", Typeface.NORMAL))
        centeredText(canvas, "v3.5", h - dp(36f) - dp(3f), 11f, 0xff334155.toInt(),
            Typeface.create("monospace", Typeface.NORMAL), 4f)
        postInvalidateOnAnimation()
    }
}