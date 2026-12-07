package com.oussama.neonrift

import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.LinearGradient
import android.graphics.Paint
import android.graphics.Path
import android.graphics.RadialGradient
import android.graphics.Shader
import android.graphics.Typeface
import android.view.View
import kotlin.math.PI
import kotlin.math.max
import kotlin.math.min
import kotlin.math.pow
import kotlin.math.sin
import kotlin.random.Random

/**
 * "Rift Portal" loading screen (redesigned): a neon crack opens in the middle of the screen as loading progresses.
 * Inside the rift: a glowing other-world with light beams and rising particles; along its edges: sparks.
 * At 100 % the rift bursts open and flashes into the next screen. API unchanged: setProgress(0..100), language.
 */
class NativeLoadingView(context: Context) : View(context) {
    private val density = resources.displayMetrics.density
    private val p = Paint(Paint.ANTI_ALIAS_FLAG)
    private val cyan = Color.rgb(82, 247, 255)
    private val purple = Color.rgb(167, 139, 250)
    private val pink = Color.rgb(236, 72, 153)
    private val green = Color.rgb(77, 255, 184)

    private val segs = 56
    private val rnd = Random(20260)
    private val jagL = FloatArray(segs + 1) { rnd.nextFloat() * 2f - 1f }
    private val jagR = FloatArray(segs + 1) { rnd.nextFloat() * 2f - 1f }
    private val jagC = FloatArray(segs + 1) { rnd.nextFloat() * 2f - 1f }
    private val stars = List(40) { floatArrayOf(rnd.nextFloat(), rnd.nextFloat(), .3f + rnd.nextFloat() * .7f, rnd.nextFloat() * 6.28f) }
    private val inner = List(34) { floatArrayOf(rnd.nextFloat(), rnd.nextFloat(), .08f + rnd.nextFloat() * .22f, rnd.nextFloat(), (it % 4).toFloat()) }
    private val sparks = List(36) { floatArrayOf(rnd.nextFloat(), rnd.nextFloat(), .5f + rnd.nextFloat(), rnd.nextFloat()) }
    private val beams = List(7) { floatArrayOf(rnd.nextFloat() * 6.28f, .4f + rnd.nextFloat() * .9f, .3f + rnd.nextFloat() * .7f) }
    // hairline lightning cracks branching from the edges: t, side, length(dp), angle, seed
    private val cracks = List(9) { floatArrayOf(.12f + rnd.nextFloat() * .76f, if (rnd.nextFloat() < .5f) -1f else 1f, 40f + rnd.nextFloat() * 90f, (rnd.nextFloat() - .5f) * 1.1f, rnd.nextFloat()) }
    private val colors = intArrayOf(cyan, purple, pink, green)

    private var current = 0f
    private var target = 0f
    private var lastTick = 0L
    private var finishAt = 0L
    private val path = Path()

    /** Language code ("ar" = Arabic texts and right-to-left bar). */
    var language: String = "ar"

    fun setProgress(value: Int) {
        target = value.coerceIn(0, 100).toFloat()
        invalidate()
    }

    private fun dp(v: Float) = v * density

    private fun centeredText(c: Canvas, value: String, y: Float, size: Float, color: Int, typeface: Typeface, spacing: Float = 0f, glow: Int = 0) {
        p.reset(); p.isAntiAlias = true; p.color = color; p.textSize = dp(size); p.typeface = typeface
        if (glow != 0) p.setShadowLayer(dp(12f), 0f, 0f, glow)
        if (spacing == 0f) c.drawText(value, (width - p.measureText(value)) / 2f, y, p)
        else {
            val chars = value.toCharArray()
            val widths = chars.map { p.measureText(it.toString()) + dp(spacing) }
            var x = (width - widths.sum() + dp(spacing)) / 2f
            chars.forEachIndexed { i, ch -> c.drawText(ch.toString(), x, y, p); x += widths[i] }
        }
        p.clearShadowLayer()
    }

    /** Half width of the rift at normalised height t (0 top .. 1 bottom). */
    private fun halfW(t: Float, open: Float, maxHalf: Float, side: FloatArray, i: Int, tsec: Float): Float {
        val lens = sin(PI.toFloat() * t.coerceIn(0f, 1f)).coerceAtLeast(0f).pow(.7f)
        val jag = 1f + .09f * side[i] + .04f * sin(tsec * 3f + i * 1.7f)
        return (dp(1.4f) + maxHalf * open) * lens * jag
    }

    override fun onDraw(canvas: Canvas) {
        super.onDraw(canvas)
        val w = width.toFloat(); val h = height.toFloat()
        val nowMs = android.os.SystemClock.uptimeMillis()
        val tsec = nowMs / 1000f
        val steps = if (lastTick == 0L) 1 else ((nowMs - lastTick) / 16.7f).coerceIn(1f, 12f).toInt()
        lastTick = nowMs
        repeat(steps) { if (Math.abs(current - target) > 0.5f) current += (target - current) * 0.18f else current = target }
        val progress = Math.round(current)
        if (progress >= 100 && finishAt == 0L) { finishAt = nowMs; UiSound.sfxName("rift_burst") }
        val fin = if (finishAt == 0L) 0f else ((nowMs - finishAt) / 800f).coerceIn(0f, 1f)
        val finE = fin * fin
        val rtl = language == "ar"

        canvas.drawColor(Color.rgb(4, 6, 14))
        // dim starfield
        p.reset(); p.isAntiAlias = true
        for (s in stars) {
            val a = (.25f + .25f * sin(tsec * s[2] * 2f + s[3])) * 255f
            p.color = (a.toInt() shl 24) or 0x00A8B8D8
            canvas.drawCircle(s[0] * w, s[1] * h, dp(.6f + s[2] * 1.1f), p)
        }

        val cx = w / 2f
        val top = h * .06f; val bot = h * .67f; val rh = bot - top
        val maxHalf = min(w * .40f, dp(150f)) * (1f + finE * 6f)
        val open = (progress / 100f).pow(.85f)
        // ambient glow around the rift
        val gr = max(dp(120f), maxHalf * (1.6f + open)) 
        p.reset(); p.isAntiAlias = true
        p.shader = RadialGradient(cx, top + rh / 2f, gr + rh * .25f, (((.16f + .14f * open) * 255f).toInt() shl 24) or 0x007C3AED, Color.TRANSPARENT, Shader.TileMode.CLAMP)
        canvas.drawCircle(cx, top + rh / 2f, gr + rh * .25f, p); p.shader = null

        // build the rift outline (jagged lens)
        path.reset()
        for (i in 0..segs) {
            val t = i / segs.toFloat()
            val x = cx + jagC[i] * dp(5f) * (1f - open * .6f) - halfW(t, open, maxHalf, jagL, i, tsec)
            val y = top + rh * t
            if (i == 0) path.moveTo(x, y) else path.lineTo(x, y)
        }
        for (i in segs downTo 0) {
            val t = i / segs.toFloat()
            path.lineTo(cx + jagC[i] * dp(5f) * (1f - open * .6f) + halfW(t, open, maxHalf, jagR, i, tsec), top + rh * t)
        }
        path.close()

        // interior: other world
        canvas.save()
        canvas.clipPath(path)
        p.reset(); p.isAntiAlias = true
        p.shader = LinearGradient(0f, top, 0f, bot, intArrayOf(0xff12062f.toInt(), 0xff3d0f6e.toInt(), 0xff07204a.toInt()), null, Shader.TileMode.CLAMP)
        canvas.drawRect(cx - maxHalf * 2f, top, cx + maxHalf * 2f, bot, p); p.shader = null
        // perspective tunnel rings rushing towards the viewer + radial guide lines
        p.style = Paint.Style.STROKE; p.strokeWidth = dp(1f)
        for (k in 0 until 9) {
            val z = ((k + tsec * .35f) % 9f) / 9f
            val sc = z.pow(2.2f)
            p.color = ((min(1f, z * 1.6f) * .22f * 255f).toInt() shl 24) or 0x00A78BFA
            canvas.drawOval(cx - (maxHalf * 1.8f * sc + dp(4f)), top + rh / 2f - (rh * .5f * sc + dp(6f)), cx + (maxHalf * 1.8f * sc + dp(4f)), top + rh / 2f + (rh * .5f * sc + dp(6f)), p)
        }
        p.color = 0x1A52F7FF
        for (k in -5..5) canvas.drawLine(cx, top + rh / 2f, cx + k * maxHalf * .5f, if (k % 2 != 0) top else bot, p)
        p.style = Paint.Style.FILL
        val core = max(dp(45f), maxHalf * .8f)
        p.shader = RadialGradient(cx, top + rh * .5f, core * 1.6f, intArrayOf(0xbfffffff.toInt(), 0x8c96f0ff.toInt(), 0x597c5afa, 0x00000000), floatArrayOf(0f, .25f, .6f, 1f), Shader.TileMode.CLAMP)
        canvas.drawRect(cx - maxHalf * 2f, top, cx + maxHalf * 2f, bot, p); p.shader = null
        p.style = Paint.Style.FILL
        for (b in beams) {  // soft vertical light beams drifting sideways
            val bx = cx + sin(tsec * b[1] + b[0]) * maxHalf * .8f
            p.color = (((.10f + .10f * b[2]) * 255f).toInt() shl 24) or 0x00B8F8FF
            canvas.drawRect(bx - dp(1f + 5f * b[2]), top, bx + dp(1f + 5f * b[2]), bot, p)
        }
        for (q in inner) {  // particles rising through the rift
            val age = (tsec * q[2] + q[3]) % 1f
            val y = bot - rh * age
            val x = cx + (q[0] - .5f) * maxHalf * 1.7f + sin(tsec + q[1] * 6f) * dp(5f)
            val a = (sin(PI.toFloat() * age) * 255f).toInt().coerceIn(0, 255)
            p.color = (a shl 24) or (colors[q[4].toInt()] and 0x00FFFFFF)
            canvas.drawCircle(x, y, dp(1f + q[1] * 2.2f), p)
        }
        // enemy silhouettes drifting around inside the rift
        val ea = min(1f, open * 2.2f)
        for (k in 0 until 4) {
            val ang = tsec * (.55f + .17f * k) + k * 1.9f
            val ex = cx + kotlin.math.cos(ang) * maxHalf * (.35f + .12f * k)
            val ey = top + rh * (.5f + .3f * sin(ang * .8f + k))
            val er = dp(6f + k * 1.5f)
            p.style = Paint.Style.FILL
            p.shader = RadialGradient(ex, ey, er * 2.6f, (((.5f * ea) * 255f).toInt() shl 24) or 0x00EC4899, Color.TRANSPARENT, Shader.TileMode.CLAMP)
            canvas.drawCircle(ex, ey, er * 2.6f, p); p.shader = null
            p.style = Paint.Style.STROKE; p.strokeWidth = dp(1.6f)
            p.color = (((.9f * ea) * 255f).toInt() shl 24) or 0x00FF7AB8
            canvas.drawCircle(ex, ey, er, p)
            p.style = Paint.Style.FILL; p.color = (((.8f * ea) * 255f).toInt() shl 24) or 0x00FFFFFF
            canvas.drawCircle(ex + er * .25f, ey - er * .15f, er * .28f, p)
        }
        p.style = Paint.Style.FILL
        canvas.restore()

        // edge glow (layered strokes: shadow layers do not work on shapes with hardware acceleration)
        p.reset(); p.isAntiAlias = true; p.style = Paint.Style.STROKE; p.strokeJoin = Paint.Join.MITER
        val pulse = .85f + .15f * sin(tsec * 4f)
        canvas.save(); canvas.translate(-dp(1.6f), 0f)
        p.strokeWidth = dp(2f); p.color = 0x8c52f7ff.toInt(); canvas.drawPath(path, p)
        canvas.translate(dp(3.2f), 0f); p.color = 0x8cec4899.toInt(); canvas.drawPath(path, p)
        canvas.restore()
        p.strokeWidth = dp(18f); p.color = ((0x1c * pulse).toInt() shl 24) or 0x0052F7FF; canvas.drawPath(path, p)
        p.strokeWidth = dp(10f); p.color = ((0x30 * pulse).toInt() shl 24) or 0x0052F7FF; canvas.drawPath(path, p)
        p.strokeWidth = dp(4.5f); p.color = ((0x70 * pulse).toInt() shl 24) or 0x0052F7FF; canvas.drawPath(path, p)
        p.strokeWidth = dp(1.6f); p.color = 0xffe6fdff.toInt(); canvas.drawPath(path, p)

        // hairline lightning cracks
        if (open > .12f) {
            val f = min(1f, (open - .12f) * 1.6f)
            for (c in cracks) {
                val t = c[0]; val i = (t * segs).toInt().coerceIn(0, segs)
                var x = cx + c[1] * halfW(t, open, maxHalf, if (c[1] < 0f) jagL else jagR, i, tsec)
                var y = top + rh * t
                var a = c[3] + if (c[1] < 0f) PI.toFloat() else 0f
                var sd = c[4] * 1000f
                val cp = Path(); cp.moveTo(x, y)
                for (n in 1..7) {
                    sd = (sd * 9301f + 49297f) % 233280f
                    a += (sd / 233280f - .5f) * .9f
                    val l = dp(c[2]) * f / 7f
                    x += kotlin.math.cos(a) * l; y += sin(a) * l * .9f
                    cp.lineTo(x, y)
                }
                val al = .55f * (.7f + .3f * sin(tsec * 3f + c[4] * 9f))
                p.strokeWidth = dp(3f); p.color = ((al * .4f * 255f).toInt() shl 24) or 0x00A78BFA; canvas.drawPath(cp, p)
                p.strokeWidth = dp(1f); p.color = ((al * 255f).toInt() shl 24) or 0x0078EBFF; canvas.drawPath(cp, p)
            }
        }

        // the player ship climbs through the rift as loading advances (its height IS the progress) and shoots out at 100 %
        run {
            val pe = (progress / 100f).let { it * it * (3f - 2f * it) }
            val sy = bot - rh * .08f - rh * .84f * pe - finE * rh * .6f
            val sx = cx + sin(tsec * 2.2f) * dp(5f) * (1f - finE)
            val sz = dp(11f) * (1f + finE * 1.5f)
            val flame = sz * (2.2f + .5f * sin(tsec * 30f))
            p.reset(); p.isAntiAlias = true
            p.shader = LinearGradient(0f, sy, 0f, sy + flame, 0xccffffff.toInt(), Color.TRANSPARENT, Shader.TileMode.CLAMP)
            val fl = Path().apply { moveTo(sx - sz * .35f, sy + sz * .6f); lineTo(sx, sy + flame); lineTo(sx + sz * .35f, sy + sz * .6f); close() }
            canvas.drawPath(fl, p); p.shader = null
            p.color = 0x6652F7FF; canvas.drawCircle(sx, sy, sz * 1.9f, p)
            val ship = Path().apply { moveTo(sx, sy - sz); lineTo(sx + sz * .8f, sy + sz * .7f); lineTo(sx, sy + sz * .3f); lineTo(sx - sz * .8f, sy + sz * .7f); close() }
            p.color = cyan; canvas.drawPath(ship, p)
            p.color = Color.WHITE; canvas.drawCircle(sx, sy, sz * .22f, p)
        }

        // tip beams above and below the rift
        p.style = Paint.Style.FILL
        p.shader = LinearGradient(0f, top - dp(46f), 0f, top, Color.TRANSPARENT, 0xcc52f7ff.toInt(), Shader.TileMode.CLAMP)
        canvas.drawRect(cx - dp(.8f), top - dp(46f), cx + dp(.8f), top, p)
        p.shader = LinearGradient(0f, bot, 0f, bot + dp(46f), 0xcc52f7ff.toInt(), Color.TRANSPARENT, Shader.TileMode.CLAMP)
        canvas.drawRect(cx - dp(.8f), bot, cx + dp(.8f), bot + dp(46f), p); p.shader = null
        // floor reflection
        p.shader = RadialGradient(cx, bot + dp(8f), maxHalf * 1.3f + dp(30f), (((.20f * open + .05f) * 255f).toInt() shl 24) or 0x0052F7FF, Color.TRANSPARENT, Shader.TileMode.CLAMP)
        canvas.save(); canvas.scale(1f, .18f, cx, bot + dp(8f))
        canvas.drawCircle(cx, bot + dp(8f), maxHalf * 1.3f + dp(30f), p); canvas.restore(); p.shader = null

        // sparks flying out of the edges
        if (open > .03f) {
            for ((k, s) in sparks.withIndex()) {
                val age = (tsec * .7f * s[2] + s[3]) % 1f
                val t = .08f + s[0] * .84f
                val side = if (k % 2 == 0) -1f else 1f
                val ei = (t * segs).toInt().coerceIn(0, segs)
                val x = cx + side * (halfW(t, open, maxHalf, jagL, ei, tsec) + age * dp(70f) * (.5f + s[1]))
                val y = top + rh * t - age * dp(45f)
                p.color = (((1f - age) * 255f).toInt() shl 24) or 0x00B8F8FF
                canvas.drawCircle(x, y, dp(1.8f) * (1f - age * .5f), p)
            }
        }

        // vignette
        p.reset(); p.isAntiAlias = true
        p.shader = RadialGradient(cx, h * .45f, h * .8f, intArrayOf(0x00000000, 0x00000000, 0x8c000000.toInt()), floatArrayOf(0f, .375f, 1f), Shader.TileMode.CLAMP)
        canvas.drawRect(0f, 0f, w, h, p); p.shader = null

        // title, subtitle
        val small = w / density <= 420f
        val tSize = if (small) 34f else 44f
        val bold = Typeface.create("sans-serif", Typeface.BOLD)
        val titleY = h * .775f
        p.reset(); p.isAntiAlias = true; p.typeface = bold; p.textSize = dp(tSize); p.letterSpacing = .08f
        val gap = dp(if (small) 8f else 12f)
        val nw = p.measureText("NEON"); val rw = p.measureText("RIFT")
        var tx = cx - (nw + gap + rw) / 2f
        p.color = cyan; p.setShadowLayer(dp(15f), 0f, 0f, 0x8852F7FF.toInt())
        canvas.drawText("NEON", tx, titleY, p); p.clearShadowLayer(); tx += nw + gap
        p.shader = LinearGradient(tx, titleY - dp(tSize), tx + rw, titleY, purple, pink, Shader.TileMode.CLAMP)
        p.setShadowLayer(dp(15f), 0f, 0f, 0x88EC4899.toInt())
        canvas.drawText("RIFT", tx, titleY, p); p.shader = null; p.clearShadowLayer()
        if (rtl) centeredText(canvas, "الساحة روغلايت", titleY + dp(26f), 13f, 0xff64748b.toInt(), bold)
        else centeredText(canvas, "ARENA ROGUELITE", titleY + dp(24f), 10f, 0xff64748b.toInt(), bold, if (small) 4f else 6f)

        // percent + thin bar
        val percentY = h * .873f
        centeredText(canvas, "$progress%", percentY, if (small) 22f else 26f, if (progress >= 100) 0xff4dffb8.toInt() else 0xfff8fafc.toInt(),
            Typeface.create("monospace", Typeface.BOLD), 2f)
        val barW = min(w - dp(64f), dp(300f)); val barX = (w - barW) / 2f; val barY = percentY + dp(14f); val bh = dp(2f)
        p.reset(); p.isAntiAlias = true; p.color = 0xff1e293b.toInt()
        canvas.drawRoundRect(barX, barY, barX + barW, barY + bh, bh, bh, p)
        val fw = barW * progress / 100f
        if (fw > 1f) {
            val f0 = if (rtl) barX + barW - fw else barX
            p.shader = LinearGradient(barX, 0f, barX + barW, 0f, intArrayOf(cyan, purple, pink), null, Shader.TileMode.CLAMP)
            canvas.drawRoundRect(f0, barY, f0 + fw, barY + bh, bh, bh, p); p.shader = null
            val hx = if (rtl) f0 else f0 + fw
            p.color = 0x4452F7FF; canvas.drawCircle(hx, barY + bh / 2f, dp(7f), p)
            p.color = Color.WHITE; canvas.drawCircle(hx, barY + bh / 2f, dp(2.6f), p)
        }
        val stage = when {
            progress < 25 -> if (rtl) "تجهيز الساحة…" else "PREPARING THE ARENA"
            progress < 55 -> if (rtl) "بناء الأعداء والبوسات…" else "BUILDING ENEMIES & BOSSES"
            progress < 85 -> if (rtl) "تحميل المؤثرات…" else "LOADING EFFECTS"
            progress < 100 -> if (rtl) "لحظات…" else "ALMOST THERE"
            else -> if (rtl) "جاهز!" else "READY"
        }
        centeredText(canvas, stage, barY + dp(26f), 11f, 0xff94a3b8.toInt(), bold, if (rtl) 0f else 1.5f)
        val tips = if (rtl) arrayOf("اجمع الكرات الزرقاء لترفع مستواك", "الدرع يحميك من ضربة واحدة", "التحرك المستمر يبقيك حياً", "البوسات تظهر كل عدة موجات")
                   else arrayOf("Collect blue orbs to level up", "Shields absorb a hit", "Keep moving to stay alive", "Bosses appear every few waves")
        val ph = nowMs % 3000
        val tipA = (min(1f, min(ph / 400f, (3000 - ph) / 400f)) * 255f).toInt().coerceIn(0, 255)
        centeredText(canvas, tips[((nowMs / 3000) % tips.size).toInt()], barY + dp(52f), 11f, (tipA shl 24) or 0x0064748b, Typeface.create("sans-serif", Typeface.NORMAL))
        centeredText(canvas, "v3.5", h - dp(16f), 10f, 0xff334155.toInt(), Typeface.create("monospace", Typeface.NORMAL), 4f)

        // finish: flash as the rift bursts open
        if (fin > 0f) {
            val a = if (fin < .25f) fin / .25f else 1f - (fin - .25f) / .75f * .55f
            p.reset(); p.color = ((a * 230f).toInt().coerceIn(0, 255) shl 24) or 0x00F0FDFF
            canvas.drawRect(0f, 0f, w, h, p)
        }
        postInvalidateOnAnimation()
    }
}
