package com.oussama.neonrift

import android.graphics.Canvas
import android.graphics.Paint
import android.graphics.Path
import android.graphics.RectF
import kotlin.math.abs
import kotlin.math.acos
import kotlin.math.cos
import kotlin.math.max
import kotlin.math.sin
import kotlin.math.sqrt

/** Draws the original SVG icons (js/core/icons.js) natively: path/circle/ellipse/rect/line/polyline, no bitmaps. */
object NeonIcons {
    private class Shape(val path: Path, val fill: Boolean, val stroke: Boolean, val fillAlpha: Float, val strokeAlpha: Float)
    private val cache = HashMap<String, Pair<Float, List<Shape>>>()
    private val attrRe = Regex("""([\w-]+)="([^"]*)"""")
    private val elRe = Regex("""<(path|circle|ellipse|rect|line|polyline|polygon)\s([^>]*?)/?>""")

    fun draw(c: Canvas, name: String, cx: Float, cy: Float, size: Float, color: Int, p: Paint) {
        val (sw, shapes) = cache.getOrPut(name) { parse(NeonIconData.svg[name] ?: NeonIconAll.svg[name] ?: return) }
        val s = size / 24f
        val save = c.save()
        c.translate(cx - size / 2f, cy - size / 2f); c.scale(s, s)
        for (sh in shapes) {
            if (sh.fill) {
                p.reset(); p.isAntiAlias = true; p.style = Paint.Style.FILL; p.color = color
                p.alpha = (255 * sh.fillAlpha * (color ushr 24) / 255f).toInt(); c.drawPath(sh.path, p)
            }
            if (sh.stroke) {
                p.reset(); p.isAntiAlias = true; p.style = Paint.Style.STROKE; p.strokeWidth = sw
                p.strokeCap = Paint.Cap.ROUND; p.strokeJoin = Paint.Join.ROUND; p.color = color
                p.alpha = (255 * sh.strokeAlpha * (color ushr 24) / 255f).toInt(); c.drawPath(sh.path, p)
            }
        }
        c.restoreToCount(save)
    }

    private fun parse(svg: String): Pair<Float, List<Shape>> {
        val root = svg.substringBefore(">")
        val rootAttrs = attrRe.findAll(root).associate { it.groupValues[1] to it.groupValues[2] }
        val sw = rootAttrs["stroke-width"]?.toFloatOrNull() ?: 1.8f
        val shapes = ArrayList<Shape>()
        for (m in elRe.findAll(svg)) {
            val tag = m.groupValues[1]
            val a = attrRe.findAll(m.groupValues[2]).associate { it.groupValues[1] to it.groupValues[2] }
            val f = a["fill"]; val st = a["stroke"]
            val fill = f == "currentColor"
            val stroke = st != "none"
            val path = Path()
            fun n(k: String) = a[k]?.toFloatOrNull() ?: 0f
            when (tag) {
                "path" -> parsePath(a["d"] ?: "", path)
                "circle" -> path.addCircle(n("cx"), n("cy"), n("r"), Path.Direction.CW)
                "ellipse" -> path.addOval(RectF(n("cx") - n("rx"), n("cy") - n("ry"), n("cx") + n("rx"), n("cy") + n("ry")), Path.Direction.CW)
                "rect" -> path.addRoundRect(RectF(n("x"), n("y"), n("x") + n("width"), n("y") + n("height")), n("rx"), n("rx"), Path.Direction.CW)
                "line" -> { path.moveTo(n("x1"), n("y1")); path.lineTo(n("x2"), n("y2")) }
                "polyline", "polygon" -> {
                    val pts = (a["points"] ?: "").trim().split(Regex("[\\s,]+")).mapNotNull { it.toFloatOrNull() }
                    for (i in 0 until pts.size / 2) if (i == 0) path.moveTo(pts[0], pts[1]) else path.lineTo(pts[i * 2], pts[i * 2 + 1])
                    if (tag == "polygon") path.close()
                }
            }
            shapes.add(Shape(path, fill, stroke, a["fill-opacity"]?.toFloatOrNull() ?: 1f, a["stroke-opacity"]?.toFloatOrNull() ?: 1f))
        }
        return sw to shapes
    }

    private fun parsePath(d: String, path: Path) {
        val tok = Regex("""[MmLlHhVvCcSsQqTtAaZz]|-?(?:\d*\.\d+|\d+\.?)(?:[eE][-+]?\d+)?""").findAll(d).map { it.value }.toList()
        var i = 0
        var cx = 0f; var cy = 0f; var sx = 0f; var sy = 0f
        var lcx = 0f; var lcy = 0f // last control point (for S)
        var cmd = 'M'
        fun num() = tok[i++].toFloat()
        fun isCmd(s: String) = s.length == 1 && s[0].isLetter()
        while (i < tok.size) {
            if (isCmd(tok[i])) cmd = tok[i++][0]
            val rel = cmd.isLowerCase()
            when (cmd.uppercaseChar()) {
                'M' -> { var x = num(); var y = num(); if (rel) { x += cx; y += cy }; path.moveTo(x, y); cx = x; cy = y; sx = x; sy = y; cmd = if (rel) 'l' else 'L'; lcx = cx; lcy = cy }
                'L' -> { var x = num(); var y = num(); if (rel) { x += cx; y += cy }; path.lineTo(x, y); cx = x; cy = y; lcx = cx; lcy = cy }
                'H' -> { var x = num(); if (rel) x += cx; path.lineTo(x, cy); cx = x; lcx = cx; lcy = cy }
                'V' -> { var y = num(); if (rel) y += cy; path.lineTo(cx, y); cy = y; lcx = cx; lcy = cy }
                'C' -> {
                    var x1 = num(); var y1 = num(); var x2 = num(); var y2 = num(); var x = num(); var y = num()
                    if (rel) { x1 += cx; y1 += cy; x2 += cx; y2 += cy; x += cx; y += cy }
                    path.cubicTo(x1, y1, x2, y2, x, y); lcx = x2; lcy = y2; cx = x; cy = y
                }
                'S' -> {
                    var x2 = num(); var y2 = num(); var x = num(); var y = num()
                    if (rel) { x2 += cx; y2 += cy; x += cx; y += cy }
                    path.cubicTo(2 * cx - lcx, 2 * cy - lcy, x2, y2, x, y); lcx = x2; lcy = y2; cx = x; cy = y
                }
                'Q' -> {
                    var x1 = num(); var y1 = num(); var x = num(); var y = num()
                    if (rel) { x1 += cx; y1 += cy; x += cx; y += cy }
                    path.quadTo(x1, y1, x, y); lcx = x1; lcy = y1; cx = x; cy = y
                }
                'A' -> {
                    val rx = num(); val ry = num(); val rot = num(); val large = num() != 0f; val sweep = num() != 0f
                    var x = num(); var y = num(); if (rel) { x += cx; y += cy }
                    arc(path, cx, cy, rx, ry, rot, large, sweep, x, y); cx = x; cy = y; lcx = cx; lcy = cy
                }
                'Z' -> { path.close(); cx = sx; cy = sy; lcx = cx; lcy = cy }
                else -> return
            }
        }
    }

    /** SVG endpoint arc → Path.arcTo (circle/ellipse without rotation is exact; rotation is applied via cubic fallback). */
    private fun arc(path: Path, x1: Float, y1: Float, rxIn: Float, ryIn: Float, rotDeg: Float, large: Boolean, sweep: Boolean, x2: Float, y2: Float) {
        var rx = abs(rxIn); var ry = abs(ryIn)
        if (rx == 0f || ry == 0f || (x1 == x2 && y1 == y2)) { path.lineTo(x2, y2); return }
        val phi = Math.toRadians(rotDeg.toDouble()); val cp = cos(phi); val sp = sin(phi)
        val dx = (x1 - x2) / 2.0; val dy = (y1 - y2) / 2.0
        val x1p = cp * dx + sp * dy; val y1p = -sp * dx + cp * dy
        val lam = x1p * x1p / (rx * rx) + y1p * y1p / (ry * ry)
        if (lam > 1) { val s = sqrt(lam); rx = (rx * s).toFloat(); ry = (ry * s).toFloat() }
        val num = rx * rx * ry * ry - rx * rx * y1p * y1p - ry * ry * x1p * x1p
        val den = rx * rx * y1p * y1p + ry * ry * x1p * x1p
        var co = sqrt(max(0.0, num / den)); if (large == sweep) co = -co
        val cxp = co * rx * y1p / ry; val cyp = -co * ry * x1p / rx
        val cx = cp * cxp - sp * cyp + (x1 + x2) / 2.0; val cy = sp * cxp + cp * cyp + (y1 + y2) / 2.0
        fun ang(ux: Double, uy: Double, vx: Double, vy: Double): Double {
            val dot = ux * vx + uy * vy; val len = sqrt(ux * ux + uy * uy) * sqrt(vx * vx + vy * vy)
            var a = acos((dot / len).coerceIn(-1.0, 1.0)); if (ux * vy - uy * vx < 0) a = -a; return a
        }
        val th1 = ang(1.0, 0.0, (x1p - cxp) / rx, (y1p - cyp) / ry)
        var dth = ang((x1p - cxp) / rx, (y1p - cyp) / ry, (-x1p - cxp) / rx, (-y1p - cyp) / ry)
        if (!sweep && dth > 0) dth -= 2 * Math.PI else if (sweep && dth < 0) dth += 2 * Math.PI
        // approximate with cubic segments of at most 90 degrees
        val segs = kotlin.math.ceil(abs(dth) / (Math.PI / 2)).toInt().coerceAtLeast(1)
        val step = dth / segs; val t = 4.0 / 3.0 * kotlin.math.tan(step / 4)
        var a0 = th1
        for (k in 0 until segs) {
            val a1 = a0 + step
            val c0 = cos(a0); val s0 = sin(a0); val c1 = cos(a1); val s1 = sin(a1)
            path.cubicTo(
                (cp * rx * (c0 - t * s0) - sp * ry * (s0 + t * c0) + cx).toFloat(),
                (sp * rx * (c0 - t * s0) + cp * ry * (s0 + t * c0) + cy).toFloat(),
                (cp * rx * (c1 + t * s1) - sp * ry * (s1 - t * c1) + cx).toFloat(),
                (sp * rx * (c1 + t * s1) + cp * ry * (s1 - t * c1) + cy).toFloat(),
                (cp * rx * c1 - sp * ry * s1 + cx).toFloat(),
                (sp * rx * c1 + cp * ry * s1 + cy).toFloat()
            )
            a0 = a1
        }
    }
}
