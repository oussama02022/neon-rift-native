package com.oussama.neonrift

import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.LinearGradient
import android.graphics.Paint
import android.graphics.RectF
import android.graphics.Shader
import android.view.MotionEvent
import android.view.View
import kotlin.math.max
import kotlin.math.min

/**
 * Native reproduction of the original #menu (index.html + main-ui.css), portrait layout.
 * Positions are taken from the original rendered at 360x780 and scaled uniformly to the screen.
 */
class NativeMenuView(
    context: Context,
    private val language: String,
    private val bestWave: Int,
    private val shards: Int,
    private val onAction: (Action) -> Unit
) : View(context) {

    enum class Action { CONTINUE, ENDLESS, STORY, DAILY_CHALLENGES, SHOP, SETTINGS, REWARDS, ACHIEVEMENTS, EXIT, INFO, DIFFICULTY, PG_ACH, PG_LB, AD_HELPER }

    private val density = resources.displayMetrics.density
    private val p = Paint(Paint.ANTI_ALIAS_FLAG)
    private val rtl = language == "ar"
    private var t = 0f
    private var pressed: Action? = null
    private var scale = 1f; private var ox = 0f; private var oy = 0f; private var lw = 360f
    private class Btn(val action: Action, val rect: RectF)
    private var brandBmp: android.graphics.Bitmap? = null; private var brandScale = 0f
    private var curShift = 0f  // vertical offset of everything below the optional continue row (hit rects are in untranslated space)
    private fun btn(a: Action, r: RectF) = Btn(a, RectF(r).also { it.offset(0f, curShift) })
    private val buttons = ArrayList<Btn>()
    private val tick = object : Runnable { override fun run() { t += 1f / 60f; invalidate(); postOnAnimation(this) } }

    override fun onAttachedToWindow() { super.onAttachedToWindow(); postOnAnimation(tick) }
    override fun onDetachedFromWindow() { removeCallbacks(tick); brandBmp?.recycle(); brandBmp = null; super.onDetachedFromWindow() }

    private fun s(key: String) = MenuStrings.t(language, key)
    private fun x(l: Float, w: Float, cw: Float) = if (rtl) l + cw - w else l

    private fun hero(c: Canvas, r: RectF, a: Action, icon: String, label: String, col: Int) {
        buttons.add(btn(a, r))
        val d = if (pressed == a) .8f else 0f
        val rr = RectF(r.left + d, r.top + d, r.right - d, r.bottom - d)
        NeonUi.round(c, rr, 16f, NeonUi.panel, if (pressed == a) (col and 0x00FFFFFF or 0x99000000.toInt()) else NeonUi.border, 1.5f, p)
        // accent bar on the start edge, clipped to the rounded card
        val save = c.save(); val clip = android.graphics.Path().apply { addRoundRect(rr, 16f, 16f, android.graphics.Path.Direction.CW) }
        c.clipPath(clip)
        p.reset(); p.color = col; c.drawRect(if (rtl) rr.right - 3f else rr.left, rr.top, if (rtl) rr.right else rr.left + 3f, rr.bottom, p)
        c.restoreToCount(save)
        val ts = 44f; val tx = if (rtl) rr.right - 20f - ts else rr.left + 20f
        val tile = RectF(tx, rr.centerY() - ts / 2, tx + ts, rr.centerY() + ts / 2)
        NeonUi.round(c, tile, 12f, col and 0x00FFFFFF or 0x22000000, col and 0x00FFFFFF or 0x44000000, 1.5f, p)
        NeonIcons.draw(c, icon, tile.centerX(), tile.centerY(), 22f, col, p)
        NeonUi.label(c, label, rr.centerX(), rr.centerY() + 6f, 17f, NeonUi.text, NeonUi.black, Paint.Align.CENTER, .02f, p)
        val ax = if (rtl) rr.left + 31f else rr.right - 31f; val ay = rr.centerY()
        p.reset(); p.isAntiAlias = true; p.style = Paint.Style.STROKE; p.strokeWidth = 2.2f; p.strokeCap = Paint.Cap.ROUND; p.strokeJoin = Paint.Join.ROUND
        p.color = col and 0x00FFFFFF or 0xA6000000.toInt()
        val dir = if (rtl) 1f else -1f
        val path = android.graphics.Path().apply { moveTo(ax - dir * 3f, ay - 6f); lineTo(ax + dir * 3f, ay); lineTo(ax - dir * 3f, ay + 6f) }
        c.drawPath(path, p)
    }

    private fun tile(c: Canvas, r: RectF, a: Action, icon: String, label: String, col: Int) {
        buttons.add(btn(a, r))
        val d = if (pressed == a) .8f else 0f
        val rr = RectF(r.left + d, r.top + d, r.right - d, r.bottom - d)
        NeonUi.round(c, rr, 16f, NeonUi.panel, NeonUi.border, 1.5f, p)
        p.reset(); p.isAntiAlias = true; p.strokeWidth = 2f; p.style = Paint.Style.STROKE
        p.shader = LinearGradient(rr.left + 14f, 0f, rr.right - 14f, 0f, intArrayOf(Color.TRANSPARENT, col and 0x00FFFFFF or 0xB3000000.toInt(), Color.TRANSPARENT), null, Shader.TileMode.CLAMP)
        c.drawLine(rr.left + 14f, rr.top + 1.5f, rr.right - 14f, rr.top + 1.5f, p)
        val ts = 36f; val tx = if (rtl) rr.right - 13f - ts else rr.left + 13f
        val tile = RectF(tx, rr.centerY() - ts / 2, tx + ts, rr.centerY() + ts / 2)
        NeonUi.round(c, tile, 10f, col and 0x00FFFFFF or 0x22000000, col and 0x00FFFFFF or 0x55000000, 1.2f, p)
        NeonIcons.draw(c, icon, tile.centerX(), tile.centerY(), 24f, col, p)
        val lx = if (rtl) tile.left - 9f else tile.right + 9f
        NeonUi.label(c, label, lx, rr.centerY() + 5f, 14.5f, Color.rgb(203, 213, 225), NeonUi.black, if (rtl) Paint.Align.RIGHT else Paint.Align.LEFT, 0f, p)
    }

    private fun stat(c: Canvas, r: RectF, icon: String, value: String, col: Int, iconFirst: Boolean) {
        NeonUi.round(c, r, 14f, NeonUi.panel, NeonUi.border, 1.5f, p)
        p.reset(); p.typeface = NeonUi.mono; p.textSize = 18f
        val tw = p.measureText(value); val total = 20f + 12f + tw; val sx = r.centerX() - total / 2f
        if (iconFirst) { NeonIcons.draw(c, icon, sx + 10f, r.centerY(), 20f, col, p); NeonUi.label(c, value, sx + 32f, r.centerY() + 6f, 18f, NeonUi.text, NeonUi.mono, Paint.Align.LEFT, 0f, p) }
        else { NeonUi.label(c, value, sx, r.centerY() + 6f, 18f, NeonUi.text, NeonUi.mono, Paint.Align.LEFT, 0f, p); NeonIcons.draw(c, icon, sx + tw + 22f, r.centerY(), 20f, col, p) }
    }

    override fun onDraw(c: Canvas) {
        buttons.clear(); curShift = 0f
        val w = width.toFloat(); val h = height.toFloat()
        // menu.js #continueBtn: a hero row above "start" while a saved run exists (everything below shifts down by one row)
        val hasSave = RunSaveStore.has(context)
        val shift = if (hasSave) 82f else 0f
        val designH = 780f + shift
        scale = max(.5f, min(w / (360f * density), h / (designH * density))) * density
        lw = w / scale; val lh = h / scale
        ox = 0f; oy = max(0f, (lh - designH) / 2f)
        c.save(); c.scale(scale, scale)
        NeonUi.backdrop(c, lw, lh, t, p)
        c.translate(0f, oy)
        val cw = min(lw - 48f, 420f); val l = (lw - cw) / 2f; val cx = lw / 2f

        NeonUi.emblem(c, cx, 52f, 35f, "bolt", t, p)
        // title: NEON (cyan) RIFT (purple→pink), glowing
        // one centered string so it can never drift; NEON stays cyan, RIFT fades purple -> pink via gradient stops
        val brand = "NEON RIFT"
        p.reset(); p.isAntiAlias = true; p.textSize = 38f; p.typeface = NeonUi.black; p.letterSpacing = .1f; p.textAlign = Paint.Align.CENTER
        val brandW = p.measureText(brand); val brandX = cx - brandW / 2f
        val brandSplit = (p.measureText("NEON ") / brandW).coerceIn(.3f, .7f)
        // owner 63: the blurred glow made every frame expensive; render the title once into a bitmap and blit it
        if (brandBmp == null || brandScale != scale) {
            brandBmp?.recycle(); brandScale = scale
            val pad = 30f; val bw = ((brandW + pad * 2f) * scale).toInt().coerceAtLeast(1); val bh = ((38f + pad * 2f) * scale).toInt().coerceAtLeast(1)
            val bm = android.graphics.Bitmap.createBitmap(bw, bh, android.graphics.Bitmap.Config.ARGB_8888); val bc = Canvas(bm); bc.scale(scale, scale)
            val q = Paint(p)
            q.setShadowLayer(18f, 0f, 0f, NeonUi.cyan and 0x00FFFFFF or 0x77000000)
            q.shader = LinearGradient(pad, 0f, pad + brandW, 0f, intArrayOf(NeonUi.cyan, NeonUi.cyan, NeonUi.purple, NeonUi.pink), floatArrayOf(0f, brandSplit - .02f, brandSplit, 1f), Shader.TileMode.CLAMP)
            bc.drawText(brand, pad + brandW / 2f, pad + 38f * .78f, q)
            brandBmp = bm
        }
        c.save(); c.translate(brandX - 30f, 132f - 30f - 38f * .78f); c.scale(1f / scale, 1f / scale); c.drawBitmap(brandBmp!!, 0f, 0f, null); c.restore()
        // subtitle with side lines
        NeonUi.label(c, "ARENA ROGUELITE", cx, 156f, 10f, Color.rgb(100, 116, 139), NeonUi.bold, Paint.Align.CENTER, .4f, p)
        p.reset(); p.color = Color.rgb(51, 65, 85); c.drawRect(l + 8f, 152.5f, l + 48f, 153.5f, p); c.drawRect(l + cw - 48f, 152.5f, l + cw - 8f, 153.5f, p)

        // top bar: best wave | info | shards
        val statW = (cw - 44f - 20f) / 2f
        stat(c, RectF(l, 171f, l + statW, 215f), "trophy", bestWave.toString(), NeonUi.gold, true)
        val info = RectF(l + statW + 10f, 171f, l + statW + 54f, 215f); buttons.add(btn(Action.INFO, info))
        NeonUi.round(c, info, 22f, NeonUi.panel, NeonUi.border, 1.5f, p)
        NeonIcons.draw(c, "info", info.centerX(), info.centerY(), 22f, NeonUi.cyan, p)
        stat(c, RectF(info.right + 10f, 171f, l + cw, 215f), "shard", shards.toString(), NeonUi.gold, false)

        // playGamesUI.js corner buttons (Play achievements + leaderboard): only where Play Games initialised; dimmed while signed out (.pg-off)
        if (PlayGamesBridge.available) {
            val off = !PlayGamesBridge.signedIn
            listOf(Action.PG_ACH to "star", Action.PG_LB to "trophy").forEachIndexed { i, (a, ic) ->
                val bx = if (rtl) l + i * 44f else l + cw - 36f - i * 44f
                val r = RectF(bx, 8f, bx + 36f, 44f); buttons.add(Btn(a, r))  // top bar area, above the design content (not shifted by the continue row)
                val pr = pressed == a
                NeonUi.round(c, r, 18f, NeonUi.panel, if (pr) NeonUi.gold else NeonUi.border, 1.5f, p)
                NeonIcons.draw(c, ic, r.centerX(), r.centerY(), 18f, if (off) Color.rgb(100, 116, 139) else NeonUi.gold, p)
            }
        }

        // adHelper.js corner button (#adHelperBtn, left corner): opens the Ad Helper panel
        run {
            val bx = if (rtl) l + cw - 36f else l
            val r = RectF(bx, 8f, bx + 36f, 44f); buttons.add(Btn(Action.AD_HELPER, r))
            NeonUi.round(c, r, 18f, NeonUi.panel, if (pressed == Action.AD_HELPER) NeonUi.cyan else NeonUi.border, 1.5f, p)
            NeonIcons.draw(c, "ad", r.centerX(), r.centerY(), 18f, NeonUi.cyan, p)
        }

        // hero buttons
        if (hasSave) hero(c, RectF(l, 229f, l + cw, 301f), Action.CONTINUE, "play", ContinueStrings.t(language), Color.rgb(74, 222, 128))
        c.translate(0f, shift); curShift = shift
        hero(c, RectF(l, 229f, l + cw, 301f), Action.ENDLESS, "infinity", s("start"), NeonUi.cyan)
        hero(c, RectF(l, 311f, l + cw, 383f), Action.STORY, "book", s("storyMode"), NeonUi.purple)
        hero(c, RectF(l, 393f, l + cw, 465f), Action.DAILY_CHALLENGES, "clock", s("dc_title"), NeonUi.gold)

        // difficulty chip
        val label = "◈  " + s("diff_" + SettingsStore.str(context, "difficulty")); p.reset(); p.typeface = NeonUi.black; p.textSize = 13.5f
        val chipW = p.measureText(label) + 36f; val chip = RectF(cx - chipW / 2, 477f, cx + chipW / 2, 506f); buttons.add(btn(Action.DIFFICULTY, chip))
        NeonUi.round(c, chip, 14.5f, Color.rgb(8, 30, 40), NeonUi.cyan and 0x00FFFFFF or 0x77000000, 1.3f, p, NeonUi.cyan and 0x00FFFFFF or 0x44000000)
        NeonUi.label(c, label, chip.centerX(), chip.centerY() + 5f, 13.5f, NeonUi.text, NeonUi.black, Paint.Align.CENTER, 0f, p)

        // tiles 2x2
        val tw = (cw - 10f) / 2f
        val defs = listOf(
            Triple(Action.SHOP, "bag", "shop") to NeonUi.gold, Triple(Action.SETTINGS, "gear", "settings") to NeonUi.cyan,
            Triple(Action.REWARDS, "gift", "daily") to NeonUi.purple, Triple(Action.ACHIEVEMENTS, "medal", "achievements") to NeonUi.gold)
        defs.forEachIndexed { i, (d, col) ->
            val col2 = i % 2; val row = i / 2
            val rx = if (rtl) l + cw - tw - col2 * (tw + 10f) else l + col2 * (tw + 10f)
            tile(c, RectF(rx, 536f + row * 78f, rx + tw, 604f + row * 78f), d.first, d.second, s(d.third), col)
        }

        // exit + footer
        val ex = RectF(l, 698f, l + cw, 740f); buttons.add(btn(Action.EXIT, ex))
        NeonUi.round(c, ex, 14f, Color.rgb(24, 8, 16), Color.rgb(74, 29, 44), 1.5f, p)
        val red = Color.rgb(255, 77, 109); val et = s("exitGame"); p.reset(); p.typeface = NeonUi.black; p.textSize = 15f
        val ew = p.measureText(et) + 30f; val ex0 = ex.centerX() - ew / 2f
        NeonIcons.draw(c, "exit", ex0 + 8f, ex.centerY(), 18f, red, p)
        NeonUi.label(c, et, ex0 + 26f, ex.centerY() + 5.5f, 15f, red, NeonUi.black, Paint.Align.LEFT, 0f, p)
        NeonUi.label(c, "NEON RIFT • v3.5", cx, 766f, 11f, Color.rgb(51, 65, 85), NeonUi.mono, Paint.Align.CENTER, .3f, p)
        c.restore()
    }

    override fun onTouchEvent(e: MotionEvent): Boolean {
        val lx = e.x / scale - ox; val ly = e.y / scale - oy
        val hit = buttons.firstOrNull { it.rect.contains(lx, ly) }?.action
        when (e.actionMasked) {
            MotionEvent.ACTION_DOWN -> { pressed = hit; invalidate() }
            MotionEvent.ACTION_MOVE -> if (hit != pressed) { pressed = null; invalidate() }
            MotionEvent.ACTION_UP -> { val a = pressed; pressed = null; invalidate(); if (a != null && a == hit) { UiSound.click(); onAction(a) } }
            MotionEvent.ACTION_CANCEL -> { pressed = null; invalidate() }
        }
        return true
    }
}
