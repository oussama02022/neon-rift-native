package com.oussama.neonrift

import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.LinearGradient
import android.graphics.Paint
import android.graphics.RectF
import android.graphics.Shader
import android.graphics.Typeface
import android.view.MotionEvent
import android.view.View
import kotlin.math.max
import kotlin.math.min
import kotlin.math.sin

/**
 * Native reproduction of the original #menu (index.html + main-ui.css). Portrait: one column
 * (header, top bar, hero buttons, tiles, exit). Wide screens keep the landscape.css two-column grid. Authored in dp like NativeLoadingView.
 */
class NativeMenuView(
    context: Context,
    private val language: String,
    private val bestWave: Int,
    private val shards: Int,
    private val onAction: (Action) -> Unit
) : View(context) {

    enum class Action { ENDLESS, STORY, DAILY_CHALLENGES, SHOP, SETTINGS, REWARDS, ACHIEVEMENTS, EXIT, INFO }

    private val density = resources.displayMetrics.density
    private val p = Paint(Paint.ANTI_ALIAS_FLAG)
    private val cyan = Color.rgb(82, 247, 255)
    private val purple = Color.rgb(167, 139, 250)
    private val pink = Color.rgb(236, 72, 153)
    private val gold = Color.rgb(255, 209, 102)
    private val green = Color.rgb(77, 255, 184)
    private val rtl = language == "ar"
    private var t = 0f
    private var pressed: Action? = null

    private class Btn(val action: Action, val rect: RectF)
    private val buttons = ArrayList<Btn>()

    private fun tr(ar: String, en: String) = if (language == "ar") ar else en
    private fun dp(v: Float) = v * density

    private fun frameLoop() { t += 1f / 60f; invalidate() }

    override fun onAttachedToWindow() { super.onAttachedToWindow(); postOnAnimation(tick) }
    override fun onDetachedFromWindow() { removeCallbacks(tick); super.onDetachedFromWindow() }
    private val tick = object : Runnable { override fun run() { frameLoop(); postOnAnimation(this) } }

    private fun text(c: Canvas, s: String, cx: Float, baseline: Float, size: Float, color: Int,
                     bold: Boolean = true, align: Paint.Align = Paint.Align.CENTER, spacing: Float = 0f) {
        p.reset(); p.isAntiAlias = true; p.color = color; p.textSize = dp(size); p.textAlign = align
        p.typeface = if (bold) Typeface.create("sans-serif-black", Typeface.BOLD) else Typeface.DEFAULT
        p.letterSpacing = spacing
        c.drawText(s, cx, baseline, p)
    }

    private fun fillRound(c: Canvas, r: RectF, radius: Float, fill: Int, stroke: Int, glow: Boolean = false) {
        p.reset(); p.isAntiAlias = true
        p.style = Paint.Style.FILL; p.color = fill; c.drawRoundRect(r, radius, radius, p)
        p.style = Paint.Style.STROKE; p.strokeWidth = dp(1.2f); p.color = stroke
        if (glow) p.setShadowLayer(dp(8f), 0f, 0f, stroke)
        c.drawRoundRect(r, radius, radius, p)
    }

    private fun hero(c: Canvas, r: RectF, a: Action, icon: String, label: String, c1: Int, c2: Int) {
        buttons.add(Btn(a, r))
        val down = pressed == a
        val rr = if (down) RectF(r.left + dp(2f), r.top + dp(2f), r.right - dp(2f), r.bottom - dp(2f)) else r
        p.reset(); p.isAntiAlias = true
        p.shader = LinearGradient(rr.left, rr.top, rr.right, rr.bottom, c1 and 0x00FFFFFF or 0x33000000, c2 and 0x00FFFFFF or 0x33000000, Shader.TileMode.CLAMP)
        c.drawRoundRect(rr, dp(14f), dp(14f), p)
        fillRound(c, rr, dp(14f), Color.TRANSPARENT, c1, true)
        val iconR = min(rr.height() * .36f, dp(20f))
        val ix = if (rtl) rr.right - dp(14f) - iconR else rr.left + dp(14f) + iconR
        p.reset(); p.isAntiAlias = true; p.color = c1 and 0x00FFFFFF or 0x40000000; c.drawCircle(ix, rr.centerY(), iconR, p)
        text(c, icon, ix, rr.centerY() + dp(7f), 18f, c1)
        text(c, label, rr.centerX(), rr.centerY() + dp(5f), 15f, Color.WHITE)
        text(c, if (rtl) "‹" else "›", if (rtl) rr.left + dp(16f) else rr.right - dp(16f), rr.centerY() + dp(6f), 18f, c1)
    }

    private fun tile(c: Canvas, r: RectF, a: Action, icon: String, label: String, color: Int) {
        buttons.add(Btn(a, r))
        val rr = if (pressed == a) RectF(r.left + dp(2f), r.top + dp(2f), r.right - dp(2f), r.bottom - dp(2f)) else r
        fillRound(c, rr, dp(12f), Color.argb(150, 10, 18, 36), color and 0x00FFFFFF or 0x88000000.toInt())
        text(c, icon, rr.centerX(), rr.centerY() - dp(2f), 20f, color)
        text(c, label, rr.centerX(), rr.bottom - dp(9f), 11f, Color.WHITE)
    }

    private fun stat(c: Canvas, r: RectF, icon: String, value: String, color: Int) {
        fillRound(c, r, dp(10f), Color.argb(150, 10, 18, 36), Color.rgb(35, 55, 78))
        text(c, "$icon  $value", r.centerX(), r.centerY() + dp(5f), 13f, color)
    }

    override fun onDraw(c: Canvas) {
        buttons.clear()
        val w = width.toFloat(); val h = height.toFloat()
        c.drawColor(Color.rgb(5, 9, 20))
        // soft drifting glow like the menuCanvas backdrop
        p.reset(); p.isAntiAlias = true
        for (i in 0 until 3) {
            val gx = w * (.2f + .3f * i) + sin(t * .4f + i * 2f) * dp(30f)
            val gy = h * (.3f + .25f * ((i + 1) % 3)) + sin(t * .3f + i) * dp(20f)
            p.shader = android.graphics.RadialGradient(gx, gy, max(w, h) * .4f,
                intArrayOf(intArrayOf(cyan, purple, pink)[i] and 0x00FFFFFF or 0x1A000000, Color.TRANSPARENT), null, Shader.TileMode.CLAMP)
            c.drawCircle(gx, gy, max(w, h) * .4f, p)
        }

        if (h > w) { drawPortrait(c, w, h); return }
        val padX = max(dp(16f), w * .03f); val padY = dp(10f)
        val maxW = min(w - padX * 2, dp(900f))
        val x0 = (w - maxW) / 2f; val gap = dp(22f); val rowGap = dp(10f)
        val colA = (maxW - gap) / 2.1f; val colB = maxW - gap - colA
        val left = if (rtl) x0 + colB + gap else x0
        val right = if (rtl) x0 else x0 + colA + gap
        val exitH = dp(34f); val exitY = h - padY - exitH
        val compact = h < dp(330f)

        // header
        var y = padY
        val iconR = dp(if (compact) 18f else 26f)
        if (!compact) {
            val cx = left + colA / 2f; val cy = y + iconR
            p.reset(); p.isAntiAlias = true; p.style = Paint.Style.STROKE; p.strokeWidth = dp(1.5f)
            p.color = cyan and 0x00FFFFFF or 0x66000000; c.drawCircle(cx, cy, iconR, p)
            p.color = purple; p.strokeWidth = dp(2.5f)
            c.drawArc(RectF(cx - iconR * .85f, cy - iconR * .85f, cx + iconR * .85f, cy + iconR * .85f), t * 90f, 110f, false, p)
            text(c, "⚡", cx, cy + dp(8f), 22f, cyan)
            y += iconR * 2 + dp(6f)
        }
        val titleSize = if (compact) 24f else 30f
        val cxA = left + colA / 2f
        text(c, "NEON", cxA - dp(titleSize * .95f), y + dp(titleSize), titleSize, cyan, true, Paint.Align.CENTER, .08f)
        text(c, "RIFT", cxA + dp(titleSize * 1.05f), y + dp(titleSize), titleSize, purple, true, Paint.Align.CENTER, .08f)
        y += dp(titleSize + 8f)
        if (!compact) { text(c, "ARENA ROGUELITE", cxA, y + dp(8f), 9f, Color.LTGRAY, true, Paint.Align.CENTER, .3f); y += dp(18f) }

        // top bar
        val barH = dp(36f)
        val bw = (colA - dp(8f) * 2 - dp(34f)) / 2f
        stat(c, RectF(left, y, left + bw, y + barH), "🏆", bestWave.toString(), gold)
        val info = RectF(left + bw + dp(8f), y + dp(1f), left + bw + dp(8f) + dp(34f), y + barH - dp(1f))
        buttons.add(Btn(Action.INFO, info)); fillRound(c, info, dp(17f), Color.argb(150, 10, 18, 36), cyan)
        text(c, "i", info.centerX(), info.centerY() + dp(5f), 14f, cyan)
        stat(c, RectF(info.right + dp(8f), y, left + colA, y + barH), "◆", shards.toString(), cyan)
        y += barH + rowGap

        // tiles 2x2
        val tilesBottom = exitY - rowGap
        val th = max(dp(40f), (tilesBottom - y - rowGap) / 2f)
        val tw = (colA - rowGap) / 2f
        val list = listOf(
            Triple(Action.SHOP, "🛍", tr("المتجر", "SHOP")) to gold,
            Triple(Action.SETTINGS, "⚙", tr("الإعدادات", "SETTINGS")) to cyan,
            Triple(Action.REWARDS, "🎁", tr("المكافآت", "REWARDS")) to purple,
            Triple(Action.ACHIEVEMENTS, "🏅", tr("الإنجازات", "ACHIEVEMENTS")) to gold
        )
        list.forEachIndexed { i, (def, col) ->
            val cx = left + (i % 2) * (tw + rowGap); val cy = y + (i / 2) * (th + rowGap)
            tile(c, RectF(cx, cy, cx + tw, cy + th), def.first, def.second, def.third, col)
        }

        // right column: hero buttons, vertically centred like align-self:center
        val heroH = min(dp(54f), (exitY - padY - rowGap * 2) / 3.4f)
        val total = heroH * 3 + rowGap * 2
        var hy = padY + (exitY - padY - total) / 2f
        hero(c, RectF(right, hy, right + colB, hy + heroH), Action.ENDLESS, "∞", tr("الوضع اللانهائي", "ENDLESS MODE"), cyan, purple); hy += heroH + rowGap
        hero(c, RectF(right, hy, right + colB, hy + heroH), Action.STORY, "📖", tr("طور القصة", "STORY MODE"), purple, pink); hy += heroH + rowGap
        hero(c, RectF(right, hy, right + colB, hy + heroH), Action.DAILY_CHALLENGES, "⏱", tr("التحديات اليومية", "DAILY CHALLENGES"), gold, Color.rgb(255, 140, 66))

        // exit row
        val ew = min(dp(320f), maxW)
        val er = RectF((w - ew) / 2f, exitY, (w + ew) / 2f, exitY + exitH)
        buttons.add(Btn(Action.EXIT, er))
        fillRound(c, er, dp(10f), Color.argb(110, 40, 10, 20), Color.rgb(255, 77, 109))
        text(c, tr("خروج من اللعبة", "EXIT GAME"), er.centerX(), er.centerY() + dp(5f), 12f, Color.rgb(255, 120, 140))
    }

    private fun drawPortrait(c: Canvas, w: Float, h: Float) {
        val padX = dp(18f); val cw = min(w - padX * 2, dp(460f)); val x0 = (w - cw) / 2f
        val gap = dp(10f)
        var y = max(dp(24f), h * .05f)
        val iconR = dp(34f); val cx = w / 2f
        p.reset(); p.isAntiAlias = true; p.style = Paint.Style.STROKE; p.strokeWidth = dp(1.5f)
        p.color = cyan and 0x00FFFFFF or 0x66000000; c.drawCircle(cx, y + iconR, iconR, p)
        p.color = purple; p.strokeWidth = dp(3f)
        c.drawArc(RectF(cx - iconR * .85f, y + iconR * .15f, cx + iconR * .85f, y + iconR * 1.85f), t * 90f, 110f, false, p)
        text(c, "⚡", cx, y + iconR + dp(10f), 28f, cyan)
        y += iconR * 2 + dp(14f)
        text(c, "NEON", cx - dp(42f), y + dp(34f), 38f, cyan, true, Paint.Align.CENTER, .08f)
        text(c, "RIFT", cx + dp(46f), y + dp(34f), 38f, purple, true, Paint.Align.CENTER, .08f)
        y += dp(48f)
        text(c, "ARENA ROGUELITE", cx, y + dp(8f), 10f, Color.LTGRAY, true, Paint.Align.CENTER, .3f)
        y += dp(30f)
        val barH = dp(40f); val bw = (cw - gap * 2 - dp(40f)) / 2f
        stat(c, RectF(x0, y, x0 + bw, y + barH), "🏆", bestWave.toString(), gold)
        val info = RectF(x0 + bw + gap, y, x0 + bw + gap + dp(40f), y + barH)
        buttons.add(Btn(Action.INFO, info)); fillRound(c, info, dp(20f), Color.argb(150, 10, 18, 36), cyan)
        text(c, "i", info.centerX(), info.centerY() + dp(5f), 15f, cyan)
        stat(c, RectF(info.right + gap, y, x0 + cw, y + barH), "◆", shards.toString(), cyan)
        y += barH + gap * 1.6f
        val exitH = dp(40f); val footer = dp(26f)
        val exitY = h - dp(14f) - footer - exitH
        val tileH = dp(64f)
        val heroH = max(dp(46f), min(dp(62f), (exitY - y - tileH * 2 - gap * 6) / 3f))
        hero(c, RectF(x0, y, x0 + cw, y + heroH), Action.ENDLESS, "∞", tr("الوضع اللانهائي", "ENDLESS MODE"), cyan, purple); y += heroH + gap
        hero(c, RectF(x0, y, x0 + cw, y + heroH), Action.STORY, "📖", tr("طور القصة", "STORY MODE"), purple, pink); y += heroH + gap
        hero(c, RectF(x0, y, x0 + cw, y + heroH), Action.DAILY_CHALLENGES, "⏱", tr("التحديات اليومية", "DAILY CHALLENGES"), gold, Color.rgb(255, 140, 66)); y += heroH + gap * 1.6f
        val tw = (cw - gap) / 2f
        val tiles = listOf(
            Triple(Action.SHOP, "🛍", tr("المتجر", "SHOP")) to gold,
            Triple(Action.SETTINGS, "⚙", tr("الإعدادات", "SETTINGS")) to cyan,
            Triple(Action.REWARDS, "🎁", tr("المكافآت", "REWARDS")) to purple,
            Triple(Action.ACHIEVEMENTS, "🏅", tr("الإنجازات", "ACHIEVEMENTS")) to gold
        )
        tiles.forEachIndexed { i, (def, col) ->
            val tx = x0 + (i % 2) * (tw + gap); val ty = y + (i / 2) * (tileH + gap)
            tile(c, RectF(tx, ty, tx + tw, ty + tileH), def.first, def.second, def.third, col)
        }
        val er = RectF(x0, exitY, x0 + cw, exitY + exitH)
        buttons.add(Btn(Action.EXIT, er))
        fillRound(c, er, dp(10f), Color.argb(110, 40, 10, 20), Color.rgb(255, 77, 109))
        text(c, tr("خروج من اللعبة", "EXIT GAME"), er.centerX(), er.centerY() + dp(5f), 13f, Color.rgb(255, 120, 140))
        text(c, "NEON RIFT • v3.5", cx, h - dp(16f), 10f, Color.GRAY)
    }

    override fun onTouchEvent(e: MotionEvent): Boolean {
        val hit = buttons.firstOrNull { it.rect.contains(e.x, e.y) }?.action
        when (e.actionMasked) {
            MotionEvent.ACTION_DOWN -> { pressed = hit; invalidate() }
            MotionEvent.ACTION_MOVE -> if (hit != pressed) { pressed = null; invalidate() }
            MotionEvent.ACTION_UP -> { val a = pressed; pressed = null; invalidate(); if (a != null && a == hit) onAction(a) }
            MotionEvent.ACTION_CANCEL -> { pressed = null; invalidate() }
        }
        return true
    }
}
