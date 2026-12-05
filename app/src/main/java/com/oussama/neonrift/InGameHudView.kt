package com.oussama.neonrift

import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.RectF
import android.graphics.Shader
import android.view.View

/** Non-interactive in-game HUD: XP bar across the top, HP bar, level / wave / kills chips (stats() layout: level,xp,xpNext,wave,hp,maxHp,...,kills). */
class InGameHudView(context: Context, private val language: String) : View(context) {
    private val d = resources.displayMetrics.density
    private val p = Paint()
    private var s = FloatArray(12)
    private val rtl get() = language == "ar"

    init { isClickable = false; isFocusable = false }

    private var boss: FloatArray? = null
    var golden: FloatArray? = null  // NativeGameView.golden(); set before update()
    // enemyPointer.js: arrow toward the nearest enemy when none has been within shooting range (600) for over a second
    private var near: FloatArray? = null
    private var powers: FloatArray? = null
    private var comp: FloatArray? = null  // [companion index or -1, hp 0..1]
    private var relicIcons: List<Pair<String, Int>> = emptyList()
    /** Equipped relics shown as small icons (relicsHud). */
    fun setRelics(items: List<Pair<String, Int>>) { relicIcons = items; invalidate() }
    private var idle = 0f
    private var lastT = 0L
    fun update(stats: FloatArray, bossInfo: FloatArray? = null, nearest: FloatArray? = null, powersLeft: FloatArray? = null, companion: FloatArray? = null) {
        if (stats.size < 9) return
        s = stats; boss = bossInfo; near = nearest; powers = powersLeft; comp = companion
        val now = android.os.SystemClock.uptimeMillis()
        val dt = if (lastT == 0L) 0f else ((now - lastT) / 1000f).coerceIn(0f, .1f)
        lastT = now
        val n = nearest
        val distDp = if (n != null && n[0] > 0.5f) n[1] * (height / d) * .5f else -1f
        idle = if (distDp < 0f || distDp <= 600f || stats[7] > 0.5f) 0f else idle + dt
        invalidate()
    }

    private fun bar(c: Canvas, x: Float, y: Float, w: Float, f: Float, col: Int, rtlFill: Boolean = false) {
        p.reset(); p.isAntiAlias = true; p.color = Color.argb(31, 255, 255, 255)
        c.drawRoundRect(RectF(x, y, x + w, y + 3f), 2f, 2f, p)
        p.color = col
        val fw = w * f.coerceIn(0f, 1f)
        if (fw > 0) c.drawRoundRect(if (rtlFill) RectF(x + w - fw, y, x + w, y + 3f) else RectF(x, y, x + fw, y + 3f), 2f, 2f, p)
    }

    override fun onDraw(c: Canvas) {
        val w = width / d
        c.save(); c.scale(d, d)
        p.reset(); p.shader = android.graphics.LinearGradient(0f, 0f, 0f, 44f, Color.argb(168, 3, 7, 18), Color.argb(0, 3, 7, 18), Shader.TileMode.CLAMP)
        c.drawRect(0f, 0f, w, 44f, p); p.shader = null
        val ar = language == "ar"
        val hp = if (s[5] > 0) (s[4] / s[5]).coerceIn(0f, 1f) else 0f
        val xp = if (s[2] > 0) (s[1] / s[2]).coerceIn(0f, 1f) else 0f
        val colW = 104f
        val red = if (hp > .5f) Color.rgb(255, 107, 107) else Color.rgb(255, 60, 80)
        // HP (left)
        val x0 = 10f
        NeonUi.label(c, "HP", x0, 20f, 9f, Color.rgb(160, 175, 200), NeonUi.black, Paint.Align.LEFT, .06f, p)
        NeonUi.label(c, "${s[4].toInt()}/${s[5].toInt()}", x0 + colW, 20f, 11f, Color.WHITE, NeonUi.black, Paint.Align.RIGHT, 0f, p)
        bar(c, x0, 25f, colW, hp, red)
        // WAVE + XP (center)
        val wave = (if (ar) "موجة " else "WAVE ") + s[3].toInt()
        NeonUi.label(c, wave, w / 2f - 6f, 22f, 12f, NeonUi.cyan, NeonUi.black, Paint.Align.RIGHT, .08f, p)
        NeonUi.label(c, "${s[1].toInt()} XP", w / 2f + 1f, 22f, 10f, NeonUi.gold, NeonUi.black, Paint.Align.LEFT, 0f, p)
        // LEVEL (right)
        val x1 = w - 10f - colW
        NeonUi.label(c, (if (ar) "المستوى" else "LEVEL"), x1 + colW, 20f, 9f, Color.rgb(160, 175, 200), NeonUi.black, Paint.Align.RIGHT, .06f, p)
        NeonUi.label(c, "${s[0].toInt()}", x1 + colW - 46f, 20f, 12f, Color.WHITE, NeonUi.black, Paint.Align.RIGHT, 0f, p)
        bar(c, x1, 25f, colW, xp, NeonUi.cyan)
        // enemy-count pill (right, under bar)
        val r = RectF(w - 10f - 56f, 62f, w - 10f, 80f)
        NeonUi.round(c, r, 9f, Color.argb(128, 5, 8, 20), Color.argb(150, 255, 107, 134), 1f, p)
        NeonUi.label(c, "☠ " + s[8].toInt(), r.centerX(), r.centerY() + 4f, 11f, Color.rgb(255, 107, 134), NeonUi.black, Paint.Align.CENTER, 0f, p)
        val b = boss
        if (b != null && b.size >= 3 && b[0] > 0.5f && b[2] > 0f) {
            val bw = w - 80f; val bx = 40f; val by = 50f
            p.reset(); p.isAntiAlias = true; p.color = Color.argb(150, 20, 4, 10)
            c.drawRoundRect(RectF(bx - 1f, by - 1f, bx + bw + 1f, by + 9f), 5f, 5f, p)
            p.shader = android.graphics.LinearGradient(bx, 0f, bx + bw, 0f, Color.rgb(255, 77, 109), Color.rgb(255, 159, 67), Shader.TileMode.CLAMP)
            c.drawRoundRect(RectF(bx, by, bx + bw * (b[1] / b[2]).coerceIn(0f, 1f), by + 8f), 4f, 4f, p); p.shader = null
            NeonUi.label(c, "👑 " + ((if (b.size >= 5 && b[4] >= 0f) BossRanks.name(language, b[4].toInt()) else null) ?: "BOSS"), w / 2f, by + 22f, 10f, Color.rgb(255, 120, 140), NeonUi.black, Paint.Align.CENTER, .1f, p)
        }
        // power badges (hud.js updatePowersHud, compact rim layout: icon + seconds, stacked under the kill pill)
        powers?.let { pw ->
            val icons = arrayOf("⋙", "♥", "✹", "◉", "✚", "✧")
            var py = 86f
            for (i in 0 until minOf(6, pw.size)) {
                if (pw[i] <= 0f) continue
                val br = RectF(w - 10f - 56f, py, w - 10f, py + 18f)
                NeonUi.round(c, br, 8f, Color.argb(153, 6, 12, 26), Color.argb(85, 82, 247, 255), 1f, p)
                NeonUi.label(c, icons[i], br.left + 14f, br.centerY() + 4f, 12f, NeonUi.cyan, NeonUi.black, Paint.Align.CENTER, 0f, p)
                NeonUi.label(c, Math.ceil(pw[i].toDouble()).toInt().toString() + "s", br.right - 8f, br.centerY() + 3.5f, 9f, NeonUi.gold, NeonUi.mono, Paint.Align.RIGHT, 0f, p)
                py += 21f
            }
        }
        comp?.let { cp ->  // companionHud badge: icon + name + hp bar (bottom-left, above the joystick area)
            val d = CompData.list.getOrNull(cp[0].toInt()) ?: return@let
            val h = height / this.d
            val br = RectF(10f, h - 250f, 118f, h - 226f)
            NeonUi.round(c, br, 10f, Color.argb(153, 6, 12, 26), d.color, 1f, p)
            NeonUi.label(c, d.icon, br.left + 14f, br.centerY() + 5f, 14f, d.color, NeonUi.black, Paint.Align.CENTER, 0f, p)
            NeonUi.label(c, CompData.t(language, "comp_" + d.id + "_name"), br.left + 28f, br.top + 10f, 9f, Color.WHITE, NeonUi.black, Paint.Align.LEFT, 0f, p)
            val bar = RectF(br.left + 28f, br.bottom - 8f, br.right - 8f, br.bottom - 4f)
            NeonUi.round(c, bar, 2f, Color.argb(120, 255, 255, 255), 0, 0f, p)
            NeonUi.round(c, RectF(bar.left, bar.top, bar.left + bar.width() * cp[1], bar.bottom), 2f, d.color, 0, 0f, p)
        }
        if (relicIcons.isNotEmpty()) {  // relicsHud: icons wrap right-to-left under the power badges
            var py = 86f + (powers?.count { it > 0f } ?: 0) * 21f + 2f
            var px = w - 10f - 9f; var col = 0
            for ((icon, tint) in relicIcons.take(12)) {
                EmojiIcons.draw(c, icon, px, py + 9f, 14f, p, tint)
                px -= 19f; col++
                if (col == 3) { col = 0; px = w - 10f - 9f; py += 19f }
            }
        }
        golden?.let { g ->  // extras.js goldPointer
            if (g.size < 4 || g[0] <= 0.5f) return@let
            val h = height / d
            val ang = g[2]; val R = minOf(w, h) * .30f
            val cx = w / 2f + Math.cos(ang.toDouble()).toFloat() * R; val cy = h / 2f + Math.sin(ang.toDouble()).toFloat() * R
            c.save(); c.translate(cx, cy); c.rotate(Math.toDegrees(ang.toDouble()).toFloat())
            val path = android.graphics.Path().apply { moveTo(-16f, -14f); lineTo(18f, 0f); lineTo(-16f, 14f); lineTo(-7f, 0f); close() }
            p.reset(); p.isAntiAlias = true; p.style = Paint.Style.FILL; p.color = Color.rgb(255, 209, 102); p.setShadowLayer(7f, 0f, 0f, Color.rgb(255, 209, 102))
            c.drawPath(path, p); p.clearShadowLayer()
            p.style = Paint.Style.STROKE; p.strokeWidth = 2f; p.strokeJoin = Paint.Join.ROUND; p.color = Color.rgb(255, 246, 214)
            c.drawPath(path, p)
            c.restore()
            NeonUi.label(c, Math.ceil(g[3].toDouble()).toInt().toString() + "s", cx, cy + 36f, 12f, Color.rgb(255, 241, 184), NeonUi.black, Paint.Align.CENTER, 0f, p)
        }
        val n = near
        if (n != null && n[0] > 0.5f && idle >= 1f) {
            val h = height / d
            val ang = n[2]; val R = minOf(w, h) * .34f
            val cx = w / 2f + Math.cos(ang.toDouble()).toFloat() * R; val cy = h / 2f + Math.sin(ang.toDouble()).toFloat() * R
            c.save(); c.translate(cx, cy); c.rotate(Math.toDegrees(ang.toDouble()).toFloat())
            val path = android.graphics.Path().apply { moveTo(-16f, -14f); lineTo(18f, 0f); lineTo(-16f, 14f); lineTo(-7f, 0f); close() }
            p.reset(); p.isAntiAlias = true; p.style = Paint.Style.FILL; p.color = Color.rgb(255, 77, 109); p.setShadowLayer(8f, 0f, 0f, Color.rgb(255, 77, 109))
            c.drawPath(path, p); p.clearShadowLayer()
            p.style = Paint.Style.STROKE; p.strokeWidth = 2f; p.strokeJoin = Paint.Join.ROUND; p.color = Color.rgb(255, 209, 218)
            c.drawPath(path, p)
            c.restore()
            NeonUi.label(c, Math.round(n[1] * h * .5f / 10f).toString() + "m", cx, cy + 34f, 12f, Color.rgb(255, 209, 218), NeonUi.black, Paint.Align.CENTER, 0f, p)
        }
        c.restore()
    }
}
