package com.oussama.neonrift

import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.RectF
import android.graphics.Shader
import android.view.View

/** Non-interactive in-game HUD: XP bar across the top, HP bar, level / wave / kills chips (stats() layout: level,xp,xpNext,wave,hp,maxHp,...,kills). */
class InGameHudView(context: Context, private var language: String) : View(context) {
    /** owner 51: the language can be changed during a run; the HUD texts follow at once. */
    fun setLanguage(code: String) { language = code; invalidate() }

    private val d = resources.displayMetrics.density
    private val p = Paint()
    private var s = FloatArray(12)
    private val rtl get() = language == "ar"

    init { isClickable = false; isFocusable = false }

    // hudRim.js smart yield: a HUD element the player / an enemy / an enemy bullet comes near drops to 12% opacity, then returns 450 ms later
    private var yieldPts: FloatArray? = null
    private val yieldHits = LongArray(8)
    fun setYieldPoints(a: FloatArray?) { yieldPts = a }
    private fun yielding(i: Int, r: RectF): Boolean {
        val now = android.os.SystemClock.uptimeMillis(); val a = yieldPts
        if (a != null) {
            var k = 0
            while (k + 2 < a.size) {
                val nx = a[k].coerceIn(r.left, r.right); val ny = a[k + 1].coerceIn(r.top, r.bottom)
                val dx = a[k] - nx; val dy = a[k + 1] - ny
                if (dx * dx + dy * dy < a[k + 2] * a[k + 2]) { yieldHits[i] = now; break }
                k += 3
            }
        }
        return yieldHits[i] != 0L && now - yieldHits[i] <= 450
    }
    private inline fun fade(c: Canvas, i: Int, r: RectF, body: () -> Unit) {
        if (yielding(i, r)) c.saveLayerAlpha(r.left - 4f, r.top - 4f, r.right + 4f, r.bottom + 4f, 31) else c.save()
        body(); c.restore()
    }

    private var boss: FloatArray? = null
    var synergy: IntArray? = null  // NativeGameView.synergyCounts(): items per element (fire, frost, shock, blast, pierce, gravity, life, guard)
    var golden: FloatArray? = null  // NativeGameView.golden(); set before update()
    // enemyPointer.js: arrow toward the nearest enemy when none has been within shooting range (600) for over a second
    private var near: FloatArray? = null
    private var powers: FloatArray? = null
    private var comp: FloatArray? = null  // [companion index or -1, hp 0..1]
    private var relicIcons: List<Pair<String, Int>> = emptyList()
    /** Equipped relics shown as small icons (relicsHud). */
    fun setRelics(items: List<Pair<String, Int>>) { relicIcons = items; invalidate() }
    private var idle = 0f
    private var popSeq = 0
    private var popAt = 0L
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
        p.reset(); p.shader = android.graphics.LinearGradient(0f, 0f, 0f, 44f, Color.argb(168, 1, 2, 5), Color.argb(0, 1, 2, 5), Shader.TileMode.CLAMP)
        c.drawRect(0f, 0f, w, 44f, p); p.shader = null
        val ar = language == "ar"
        val hp = if (s[5] > 0) (s[4] / s[5]).coerceIn(0f, 1f) else 0f
        val xp = if (s[2] > 0) (s[1] / s[2]).coerceIn(0f, 1f) else 0f
        val colW = 104f
        val red = if (hp > .5f) Color.rgb(255, 107, 107) else Color.rgb(255, 60, 80)
        // HP (left)
        val x0 = 10f
        fade(c, 0, RectF(x0 - 2f, 8f, x0 + colW + 2f, 32f)) {
        NeonUi.label(c, HudStrings.hp(language), x0, 20f, 9f, Color.rgb(160, 175, 200), NeonUi.black, Paint.Align.LEFT, .06f, p)
        NeonUi.label(c, "${s[4].toInt()}/${s[5].toInt()}", x0 + colW, 20f, 11f, Color.WHITE, NeonUi.black, Paint.Align.RIGHT, 0f, p)
        bar(c, x0, 25f, colW, hp, red)
        }
        // WAVE + XP (center)
        fade(c, 1, RectF(w / 2f - 70f, 8f, w / 2f + 70f, 30f)) {
        val wave = (HudStrings.wave(language) + " ") + s[3].toInt()
        NeonUi.label(c, wave, w / 2f - 6f, 22f, 12f, NeonUi.cyan, NeonUi.black, Paint.Align.RIGHT, .08f, p)
        NeonUi.label(c, "${s[1].toInt()} " + HudStrings.xp(language), w / 2f + 1f, 22f, 10f, NeonUi.gold, NeonUi.black, Paint.Align.LEFT, 0f, p)
        }
        // LEVEL (right)
        val x1 = w - 10f - colW
        fade(c, 2, RectF(x1 - 2f, 8f, x1 + colW + 2f, 32f)) {
        NeonUi.label(c, HudStrings.level(language), x1 + colW, 20f, 9f, Color.rgb(160, 175, 200), NeonUi.black, Paint.Align.RIGHT, .06f, p)
        NeonUi.label(c, "${s[0].toInt()}", x1 + colW - 46f, 20f, 12f, Color.WHITE, NeonUi.black, Paint.Align.RIGHT, 0f, p)
        bar(c, x1, 25f, colW, xp, NeonUi.cyan)
        }
        // enemy-count pill (right, under bar)
        val r = RectF(w - 10f - 56f, 62f, w - 10f, 80f)
        fade(c, 3, r) {
        NeonUi.round(c, r, 9f, Color.argb(128, 2, 2, 6), Color.argb(150, 255, 107, 134), 1f, p)
        NeonUi.label(c, if (s.size > 14 && s[13] >= 0) (if (rtl) s[13].toInt().toString() + " / " + s[14].toInt() + " ☠" else "☠ " + s[13].toInt() + " / " + s[14].toInt()) else (if (rtl) s[8].toInt().toString() + " ☠" else "☠ " + s[8].toInt()), r.centerX(), r.centerY() + 4f, 11f, Color.rgb(255, 107, 134), NeonUi.black, Paint.Align.CENTER, 0f, p)
        }
        val b = boss
        if (b != null && b.size >= 3 && b[0] > 0.5f && b[2] > 0f) {
            val bw = w - 80f; val bx = 40f; val by = 50f
            fade(c, 4, RectF(bx, by - 2f, bx + bw, by + 30f)) {
            p.reset(); p.isAntiAlias = true; p.color = Color.argb(150, 20, 4, 10)
            c.drawRoundRect(RectF(bx - 1f, by - 1f, bx + bw + 1f, by + 9f), 5f, 5f, p)
            p.shader = android.graphics.LinearGradient(bx, 0f, bx + bw, 0f, Color.rgb(255, 77, 109), Color.rgb(255, 159, 67), Shader.TileMode.CLAMP)
            c.drawRoundRect(RectF(bx, by, bx + bw * (b[1] / b[2]).coerceIn(0f, 1f), by + 8f), 4f, 4f, p); p.shader = null
            NeonUi.label(c, "👑 " + ((if (b.size >= 5) BossRanks.name(language, b[4].toInt()) else null) ?: "BOSS"), w / 2f, by + 22f, 10f, Color.rgb(255, 120, 140), NeonUi.black, Paint.Align.CENTER, .1f, p)
            }
        }
        // power badges (hud.js updatePowersHud, compact rim layout: icon + seconds, stacked under the kill pill)
        powers?.let { pw ->
            val icons = arrayOf("⋙", "♥", "✹", "◉", "✚", "✧")
            var py = 86f
            fade(c, 5, RectF(w - 66f, 84f, w - 8f, 84f + 21f * pw.take(6).count { it > 0f })) {
            for (i in 0 until minOf(6, pw.size)) {
                if (pw[i] <= 0f) continue
                val br = RectF(w - 10f - 56f, py, w - 10f, py + 18f)
                NeonUi.round(c, br, 8f, Color.argb(153, 2, 4, 8), Color.argb(85, 82, 247, 255), 1f, p)
                NeonUi.label(c, icons[i], br.left + 14f, br.centerY() + 4f, 12f, NeonUi.cyan, NeonUi.black, Paint.Align.CENTER, 0f, p)
                NeonUi.label(c, Math.ceil(pw[i].toDouble()).toInt().toString() + "s", br.right - 8f, br.centerY() + 3.5f, 9f, NeonUi.gold, NeonUi.mono, Paint.Align.RIGHT, 0f, p)
                py += 21f
            }
            }
        }
        // extras.js xFxHud chips: name + time bar (dur 10 s), border/text in the power colour
        powers?.let { pw ->
            if (pw.size < 9) return@let
            val kinds = arrayOf("overdrive" to Color.rgb(255, 217, 61), "shield" to Color.rgb(82, 247, 255), "magnet" to Color.rgb(255, 92, 214))
            var cy = 86f + pw.take(6).count { it > 0f } * 21f
            for (k in 0 until 3) {
                val t = pw[6 + k]; if (t <= 0f) continue
                val br = RectF(w - 10f - 56f, cy, w - 10f, cy + 22f)
                NeonUi.round(c, br, 8f, Color.argb(153, 2, 4, 8), kinds[k].second, 1f, p)
                NeonUi.label(c, XFxStrings.name(kinds[k].first, language), br.centerX(), br.top + 11f, 9f, kinds[k].second, NeonUi.black, Paint.Align.CENTER, 0f, p)
                val bar = RectF(br.left + 6f, br.bottom - 6f, br.right - 6f, br.bottom - 3f)
                NeonUi.round(c, bar, 1.5f, Color.argb(60, 255, 255, 255), 0, 0f, p)
                NeonUi.round(c, RectF(bar.left, bar.top, bar.left + bar.width() * (t / 10f).coerceIn(0f, 1f), bar.bottom), 1.5f, kinds[k].second, 0, 0f, p)
                cy += 25f
            }
        }
        // vfx.js combo badge (left edge, 44% of the height): x N + label + time bar; milestone pop-up above it for 1.1 s
        if (s.size > 19) {
            val gold = Color.rgb(255, 209, 102)
            val cy = height / d * .44f
            val cn = s[15].toInt()
            if (cn >= 3) {
                val box = RectF(6f, cy - 24f, 70f, cy + 24f)
                fade(c, 6, box) {
                    p.reset(); p.color = Color.argb(170, 255, 209, 102)
                    c.drawRect(6f, cy - 21f, 9f, cy + 21f, p)
                    NeonUi.label(c, "×", 14f, cy + 2f, 11f, Color.argb(205, 255, 209, 102), NeonUi.black, Paint.Align.LEFT, 0f, p)
                    NeonUi.label(c, cn.toString(), 23f, cy + 2f, 22f, gold, NeonUi.black, Paint.Align.LEFT, 0f, p)
                    NeonUi.label(c, ComboStrings.label(language), 14f, cy + 14f, 8f, Color.argb(204, 255, 209, 102), NeonUi.black, Paint.Align.LEFT, .15f, p)
                    p.reset(); p.color = Color.argb(34, 255, 209, 102)
                    c.drawRoundRect(RectF(14f, cy + 18f, 58f, cy + 20f), 1f, 1f, p)
                    p.shader = android.graphics.LinearGradient(14f, 0f, 58f, 0f, Color.rgb(255, 159, 67), gold, Shader.TileMode.CLAMP)
                    c.drawRoundRect(RectF(14f, cy + 18f, 14f + 44f * s[16].coerceIn(0f, 1f), cy + 20f), 1f, 1f, p); p.shader = null
                }
            }
            if (s[17].toInt() != popSeq) { popSeq = s[17].toInt(); popAt = android.os.SystemClock.uptimeMillis() }
            val age = (android.os.SystemClock.uptimeMillis() - popAt) / 1100f
            if (popSeq > 0 && age in 0f..1f) {  // comboPopIn: slide in 0-15%, hold to 70%, fade/rise to 100%
                val a = if (age < .15f) age / .15f else if (age < .7f) 1f else 1f - (age - .7f) / .3f
                val rise = if (age < .15f) (1f - age / .15f) * -10f else 0f
                val txt = ComboStrings.milestone(language, s[18].toInt(), s[19].toInt())
                val tw = txt.length * 7.2f + 18f
                val pr = RectF(6f + rise, cy - 54f - (if (age > .7f) (age - .7f) / .3f * 8f else 0f), 6f + rise + tw, cy - 36f - (if (age > .7f) (age - .7f) / .3f * 8f else 0f))
                c.saveLayerAlpha(pr.left - 4f, pr.top - 4f, pr.right + 4f, pr.bottom + 4f, (a * 255).toInt().coerceIn(0, 255))
                NeonUi.round(c, pr, 8f, Color.argb(153, 2, 2, 4), Color.argb(136, 255, 209, 102), 1f, p)
                NeonUi.label(c, txt, pr.left + 9f, pr.centerY() + 4f, 12f, gold, NeonUi.black, Paint.Align.LEFT, .05f, p)
                c.restore()
            }
        }
        synergy?.let { sy ->  // synergy resonance: one chip per element with 2+ active items (docs/SYNERGY_PLAN.md), above the companion badge
            val icons = arrayOf("\uD83D\uDD25", "\u2744\uFE0F", "\u26A1", "\uD83D\uDCA5", "\uD83C\uDFAF", "\uD83C\uDF00", "\u2764\uFE0F", "\uD83D\uDEE1\uFE0F")
            val cols = intArrayOf(Color.rgb(255, 120, 60), Color.rgb(140, 210, 255), Color.rgb(255, 230, 90), Color.rgb(255, 170, 70), Color.rgb(200, 200, 255), Color.rgb(170, 110, 255), Color.rgb(255, 110, 160), Color.rgb(110, 230, 200))
            val h = height / this.d
            var cx = 10f
            for (i in 0 until minOf(8, sy.size)) {
                if (sy[i] < 2) continue
                val r = RectF(cx, h - 280f, cx + 34f, h - 258f)
                fade(c, 7, r) {
                    NeonUi.round(c, r, 8f, Color.argb(153, 2, 4, 8), cols[i], if (sy[i] >= 3) 1.6f else 1f, p)
                    NeonUi.label(c, icons[i], r.left + 11f, r.centerY() + 5f, 11f, cols[i], NeonUi.black, Paint.Align.CENTER, 0f, p)
                    NeonUi.label(c, sy[i].toString(), r.right - 9f, r.centerY() + 4f, 10f, Color.WHITE, NeonUi.black, Paint.Align.CENTER, 0f, p)
                }
                cx += 38f
            }
        }
        comp?.let { cp ->  // companionHud badge: icon + name + hp bar (bottom-left, above the joystick area)
            val d = CompData.list.getOrNull(cp[0].toInt()) ?: return@let
            val h = height / this.d
            val br = RectF(10f, h - 250f, 118f, h - 226f)
            fade(c, 6, br) {
            NeonUi.round(c, br, 10f, Color.argb(153, 2, 4, 8), d.color, 1f, p)
            NeonUi.label(c, d.icon, br.left + 14f, br.centerY() + 5f, 14f, d.color, NeonUi.black, Paint.Align.CENTER, 0f, p)
            NeonUi.label(c, CompData.t(language, "comp_" + d.id + "_name"), br.left + 28f, br.top + 10f, 9f, Color.WHITE, NeonUi.black, Paint.Align.LEFT, 0f, p)
            val bar = RectF(br.left + 28f, br.bottom - 8f, br.right - 8f, br.bottom - 4f)
            NeonUi.round(c, bar, 2f, Color.argb(120, 255, 255, 255), 0, 0f, p)
            NeonUi.round(c, RectF(bar.left, bar.top, bar.left + bar.width() * cp[1], bar.bottom), 2f, d.color, 0, 0f, p)
            }
        }
        if (relicIcons.isNotEmpty()) {  // relicsHud: icons wrap right-to-left under the power badges
            var py = 86f + (powers?.take(6)?.count { it > 0f } ?: 0) * 21f + (powers?.let { pw -> if (pw.size >= 9) pw.drop(6).count { it > 0f } * 25f else 0f } ?: 0f) + 2f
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
