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

/** Native reproduction of #languageSelectPanel (index.html + main-ui.css): emblem, gradient title, 2-column grid, gradient continue button. */
class NativeLanguageView(
    context: Context,
    initial: String,
    private val onConfirm: (String) -> Unit
) : View(context) {
    private class Lang(val code: String, val name: String, val flag: String)
    private val langs = listOf(
        Lang("ar", "العربية", "🇩🇿"), Lang("en", "English", "🇬🇧"), Lang("es", "Español", "🇪🇸"), Lang("zh", "简体中文", "🇨🇳"),
        Lang("ja", "日本語", "🇯🇵"), Lang("fr", "Français", "🇫🇷"), Lang("pt", "Português", "🇵🇹"), Lang("ru", "Русский", "🇷🇺"),
        Lang("de", "Deutsch", "🇩🇪"), Lang("id", "Bahasa Indonesia", "🇮🇩"), Lang("hi", "हिन्दी", "🇮🇳"), Lang("tr", "Türkçe", "🇹🇷"))
    private var selected = initial
    private val density = resources.displayMetrics.density
    private val p = Paint(Paint.ANTI_ALIAS_FLAG)
    private var t = 0f
    private var scale = 1f; private var oy = 0f
    private val cards = ArrayList<Pair<String, RectF>>()
    private var confirm = RectF()
    private var down: String? = null
    private val tick = object : Runnable { override fun run() { t += 1f / 60f; invalidate(); postOnAnimation(this) } }

    override fun onAttachedToWindow() { super.onAttachedToWindow(); postOnAnimation(tick) }
    override fun onDetachedFromWindow() { removeCallbacks(tick); super.onDetachedFromWindow() }

    override fun onDraw(c: Canvas) {
        cards.clear()
        val w = width.toFloat(); val h = height.toFloat()
        scale = max(.5f, min(w / (360f * density), h / (700f * density))) * density
        val lw = w / scale; val lh = h / scale
        c.save(); c.scale(scale, scale)
        NeonUi.backdrop(c, lw, lh, t, p)
        oy = max(0f, (lh - 700f) / 2f); c.translate(0f, oy)
        val cx = lw / 2f; val cw = min(lw - 64f, 420f); val l = (lw - cw) / 2f
        val ui = selected

        NeonUi.emblem(c, cx, 78f, 37f, "globe", t, p)
        NeonUi.gradientTitle(c, "SELECT LANGUAGE", cx, 168f, 24f, .2f, p)
        NeonUi.label(c, MenuStrings.t(ui, "langSelect_sub"), cx, 202f, 13f, Color.rgb(100, 116, 139), NeonUi.bold, Paint.Align.CENTER, .03f, p)

        val gw = (cw - 10f) / 2f; val ch = 50f
        langs.forEachIndexed { i, lang ->
            val col = i % 2; val row = i / 2
            val r = RectF(l + col * (gw + 10f), 228f + row * 60.5f, l + col * (gw + 10f) + gw, 228f + row * 60.5f + ch)
            cards.add(lang.code to r)
            val on = lang.code == selected; val rtl = lang.code == "ar"
            val rr = if (down == lang.code) RectF(r.left + .8f, r.top + .8f, r.right - .8f, r.bottom - .8f) else r
            NeonUi.round(c, rr, 16f, if (on) Color.rgb(10, 26, 44) else NeonUi.panel, if (on) NeonUi.cyan else NeonUi.border, if (on) 1.6f else 1.5f, p, if (on) NeonUi.cyan and 0x00FFFFFF or 0x66000000 else 0)
            val fx = if (rtl) rr.right - 40f else rr.left + 13f
            NeonUi.label(c, lang.flag, fx, rr.centerY() + 9f, 26f, Color.WHITE, NeonUi.bold, Paint.Align.LEFT, 0f, p)
            val tx = if (rtl) rr.right - 50f else rr.left + 52f; val al = if (rtl) Paint.Align.RIGHT else Paint.Align.LEFT
            // long names ("Bahasa Indonesia") shrink to stay inside the card instead of spilling out of it
            val maxW = rr.width() - 52f - 14f - (if (on) 22f else 0f)
            p.reset(); p.typeface = NeonUi.black; p.textSize = 15f
            val nameSize = (15f * (maxW / p.measureText(lang.name).coerceAtLeast(1f))).coerceIn(9f, 15f)
            NeonUi.label(c, lang.name, tx, rr.centerY() - 1f, nameSize, if (on) Color.WHITE else NeonUi.slate, NeonUi.black, al, 0f, p)
            NeonUi.label(c, lang.code.uppercase(), tx, rr.centerY() + 14f, 11f, if (on) NeonUi.cyan else Color.rgb(71, 85, 105), NeonUi.mono, al, .2f, p)
            if (on) {
                val kx = if (rtl) rr.left + 22f else rr.right - 22f
                p.reset(); p.isAntiAlias = true; p.color = NeonUi.cyan; c.drawCircle(kx, rr.centerY(), 10.5f, p)
                NeonIcons.draw(c, "check", kx, rr.centerY(), 14f, Color.rgb(4, 14, 25), p)
            }
        }

        // continue button: cyan → purple → pink gradient
        confirm = RectF(l, 228f + 6 * 60.5f + 4f, l + cw, 228f + 6 * 60.5f + 56f)
        val bb = if (down == "_ok") RectF(confirm.left + .8f, confirm.top + .8f, confirm.right - .8f, confirm.bottom - .8f) else confirm
        p.reset(); p.isAntiAlias = true
        p.shader = LinearGradient(bb.left, 0f, bb.right, 0f, intArrayOf(NeonUi.cyan, NeonUi.purple, NeonUi.pink), floatArrayOf(0f, .5f, 1f), Shader.TileMode.CLAMP)
        p.setShadowLayer(18f, 0f, 6f, NeonUi.cyan and 0x00FFFFFF or 0x44000000)
        c.drawRoundRect(bb, 18f, 18f, p)
        val txt = MenuStrings.t(ui, "langSelect_confirm").uppercase(); p.reset(); p.typeface = NeonUi.black; p.textSize = 17f; p.letterSpacing = .12f
        val tw = p.measureText(txt) + 34f; val sx = bb.centerX() - tw / 2f
        NeonIcons.draw(c, "check", sx + 10f, bb.centerY(), 20f, Color.rgb(8, 12, 24), p)
        NeonUi.label(c, txt, sx + 34f, bb.centerY() + 6f, 17f, Color.rgb(8, 12, 24), NeonUi.black, Paint.Align.LEFT, .12f, p)
        c.restore()
    }

    private fun hit(e: MotionEvent): String? {
        val lx = e.x / scale; val ly = e.y / scale - oy
        if (confirm.contains(lx, ly)) return "_ok"
        return cards.firstOrNull { it.second.contains(lx, ly) }?.first
    }

    override fun onTouchEvent(e: MotionEvent): Boolean {
        val h = hit(e)
        when (e.actionMasked) {
            MotionEvent.ACTION_DOWN -> { down = h; invalidate() }
            MotionEvent.ACTION_MOVE -> if (h != down) { down = null; invalidate() }
            MotionEvent.ACTION_UP -> {
                val d = down; down = null
                if (d != null && d == h) { UiSound.click(); if (d == "_ok") onConfirm(selected) else selected = d }
                invalidate()
            }
            MotionEvent.ACTION_CANCEL -> { down = null; invalidate() }
        }
        return true
    }
}
