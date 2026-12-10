package com.oussama.neonrift

import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.LinearGradient
import android.graphics.Paint
import android.graphics.RadialGradient
import android.graphics.RectF
import android.graphics.Shader
import android.graphics.Typeface
import kotlin.math.PI
import kotlin.math.cos
import kotlin.math.max
import kotlin.math.sin

/** Shared look of the original menu/language screens (main-ui.css). All sizes are dp; callers pre-scale the canvas. */
object NeonUi {
    val cyan = Color.rgb(82, 247, 255)
    val purple = Color.rgb(167, 139, 250)
    val pink = Color.rgb(236, 72, 153)
    val gold = Color.rgb(255, 209, 102)
    val panel = Color.rgb(6, 9, 16)         // OLED: near-black panels, a touch lighter than pure black so buttons/cards stay visible
    val border = Color.rgb(36, 50, 74)      // readable border on pure black
    val slate = Color.rgb(148, 163, 184)
    val text = Color.rgb(224, 242, 254)     // #e0f2fe
    val bg = Color.BLACK  // OLED: true black
    val black = Typeface.create("sans-serif-black", Typeface.BOLD)
    val bold = Typeface.create("sans-serif", Typeface.BOLD)
    val mono = Typeface.create("monospace", Typeface.BOLD)

    // OWNER 22: the backdrop (6 radial gradients + paint resets) was rebuilt on every frame of every animated menu screen. The blobs drift
    // by ~0.4 %/s, so it is baked into a half-resolution bitmap that is refreshed 4x per second and merely blitted in between.
    private var bdBmp: Bitmap? = null
    private var bdW = 0
    private var bdH = 0
    private var bdQ = -1L
    private val bdPaint = Paint().apply { isFilterBitmap = true }
    private val bdTmp = Paint()

    /** Faint drifting colour blobs, like the canvas behind the original menu. */
    fun backdrop(c: Canvas, w: Float, h: Float, t: Float, p: Paint) {
        val bw = (w / 2f).toInt().coerceAtLeast(1); val bh = (h / 2f).toInt().coerceAtLeast(1)
        var b = bdBmp
        if (b == null || bdW != bw || bdH != bh) { b?.recycle(); b = Bitmap.createBitmap(bw, bh, Bitmap.Config.ARGB_8888); bdBmp = b; bdW = bw; bdH = bh; bdQ = -1L }
        val q = (t * 4f).toLong()
        if (q != bdQ) {
            bdQ = q
            val bc = Canvas(b!!); bc.scale(.5f, .5f)
            drawBackdrop(bc, w, h, q / 4f, bdTmp)
        }
        c.drawBitmap(b!!, null, RectF(0f, 0f, w, h), bdPaint)
    }

    private fun drawBackdrop(c: Canvas, w: Float, h: Float, t: Float, p: Paint) {
        c.drawColor(bg)
        val cols = intArrayOf(cyan, purple, pink, Color.rgb(77, 255, 184), cyan, purple)
        for (i in cols.indices) {
            val x = w * ((i * 0.37f + 0.1f + t * 0.004f * (i + 1)) % 1f)
            val y = h * ((i * 0.53f + 0.05f + sin(t * .2f + i) * .02f) % 1f)
            val r = 22f * (1 + i % 3)
            p.reset(); p.isAntiAlias = true
            p.shader = RadialGradient(x, y, r, cols[i] and 0x00FFFFFF or 0x14000000, Color.TRANSPARENT, Shader.TileMode.CLAMP)
            c.drawCircle(x, y, r, p)
        }
    }

    fun round(c: Canvas, r: RectF, rad: Float, fill: Int, stroke: Int, sw: Float, p: Paint, glow: Int = 0) {
        p.reset(); p.isAntiAlias = true; p.style = Paint.Style.FILL; p.color = fill
        if (glow != 0) p.setShadowLayer(14f, 0f, 0f, glow)
        c.drawRoundRect(r, rad, rad, p)
        p.reset(); p.isAntiAlias = true; p.style = Paint.Style.STROKE; p.strokeWidth = sw; p.color = stroke
        c.drawRoundRect(r, rad, rad, p)
    }

    fun label(c: Canvas, s: String, x: Float, y: Float, size: Float, color: Int, tf: Typeface, align: Paint.Align, spacing: Float, p: Paint) {
        p.reset(); p.isAntiAlias = true; p.color = color; p.textSize = size; p.typeface = tf; p.textAlign = align; p.letterSpacing = spacing
        c.drawText(s, x, y, p)
    }

    /** Gradient glowing title (cyan → purple → pink) as in `.lang-select-title`. */
    private class TitleBmp(val bmp: Bitmap, val x: Float, val y: Float)
    private val titleCache = HashMap<String, TitleBmp>()
    fun gradientTitle(c: Canvas, s: String, cx: Float, y: Float, size: Float, spacing: Float, p: Paint) {
        // owner 63: the blurred glow is rendered once per (text,size) into a bitmap instead of every frame
        val m = c.matrix; val sc = FloatArray(9).also { m.getValues(it) }[android.graphics.Matrix.MSCALE_X].coerceAtLeast(.5f)
        val key = "$s|$size|$spacing|$sc"
        var tb = titleCache[key]
        if (tb == null) {
            val q = Paint(); q.isAntiAlias = true; q.textSize = size; q.typeface = black; q.letterSpacing = spacing; q.textAlign = Paint.Align.LEFT
            val w = q.measureText(s); val pad = size * .8f
            val bw = ((w + pad * 2f) * sc).toInt().coerceAtLeast(1); val bh = ((size * 1.4f + pad * 2f) * sc).toInt().coerceAtLeast(1)
            val bm = Bitmap.createBitmap(bw, bh, Bitmap.Config.ARGB_8888); val bc = Canvas(bm); bc.scale(sc, sc)
            q.shader = LinearGradient(pad, 0f, pad + w, 0f, intArrayOf(cyan, purple, pink), floatArrayOf(0f, .5f, 1f), Shader.TileMode.CLAMP)
            q.setShadowLayer(size * .5f, 0f, 0f, cyan and 0x00FFFFFF or 0x66000000)
            bc.drawText(s, pad, pad + size, q)
            tb = TitleBmp(bm, w / 2f + pad, pad + size); titleCache[key] = tb
        }
        c.save(); c.translate(cx - tb.x, y - tb.y); c.scale(1f / sc, 1f / sc); c.drawBitmap(tb.bmp, 0f, 0f, null); c.restore()
    }

    /** Round emblem: dashed outer ring, two rotating gradient arcs, dark core with an icon (`.menu-icon` / `.lang-select-icon`). */
    fun emblem(c: Canvas, cx: Float, cy: Float, r: Float, icon: String, t: Float, p: Paint) {
        p.reset(); p.isAntiAlias = true; p.style = Paint.Style.STROKE; p.strokeWidth = r * .02f + .6f
        p.color = cyan and 0x00FFFFFF or 0x40000000
        p.pathEffect = android.graphics.DashPathEffect(floatArrayOf(1.5f, 3.5f), 0f)
        c.drawCircle(cx, cy, r, p)
        p.reset(); p.isAntiAlias = true; p.style = Paint.Style.STROKE; p.strokeWidth = r * .045f + .8f; p.strokeCap = Paint.Cap.ROUND
        val ar = r * .86f; val box = RectF(cx - ar, cy - ar, cx + ar, cy + ar)
        p.color = cyan; c.drawArc(box, -80f + t * 40f, 100f, false, p)
        p.color = pink; c.drawArc(box, 100f + t * 40f, 100f, false, p)
        val ir = r * .64f
        p.reset(); p.isAntiAlias = true; p.style = Paint.Style.FILL
        p.shader = RadialGradient(cx, cy, ir, Color.rgb(5, 14, 20), Color.rgb(2, 7, 11), Shader.TileMode.CLAMP)
        c.drawCircle(cx, cy, ir, p)
        p.reset(); p.isAntiAlias = true; p.style = Paint.Style.STROKE; p.strokeWidth = .8f; p.color = cyan and 0x00FFFFFF or 0x55000000
        c.drawCircle(cx, cy, ir, p)
        NeonIcons.draw(c, icon, cx, cy, ir * 1.05f, cyan, p)
    }
}
