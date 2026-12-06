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

/** In-game HUD buttons (pause, settings), styled like #pause / #hudSettings of the original. */
class HudButtonsView(context: Context, private val onTap: (Int) -> Unit) : View(context) {
    private val density = resources.displayMetrics.density
    private val p = Paint(Paint.ANTI_ALIAS_FLAG)
    private var down = -1
    var paused = false
        set(v) { field = v; invalidate() }
    private val size = 28f; private val gap = 4f  // hud-rim.css: 28px buttons, 4px gap
    var rtl = false  // original: DOM order pause, stats, settings mirrors in RTL (Arabic)
    private fun rect(i: Int): RectF { val k = if (rtl) 2 - i else i; return RectF(2f + k * (size + gap), 2f, 2f + k * (size + gap) + size, 2f + size) }
    override fun onMeasure(w: Int, h: Int) {
        setMeasuredDimension(((3 * size + 2 * gap + 4f) * density).toInt(), ((size + 4f) * density).toInt())
    }
    override fun onDraw(c: Canvas) {
        c.save(); c.scale(density, density); alpha = .5f
        for (i in 0..2) {
            val r = rect(i); val d = if (down == i) 1f else 0f
            NeonUi.round(c, RectF(r.left + d, r.top + d, r.right - d, r.bottom - d), 8f, Color.argb(204, 5, 10, 20), Color.argb(85, 82, 247, 255), 1f, p)
            NeonIcons.draw(c, if (i == 0) (if (paused) "play" else "pause") else if (i == 1) "chart" else "gear", r.centerX(), r.centerY(), 15f, NeonUi.cyan, p)
        }
        c.restore()
    }
    override fun onTouchEvent(e: MotionEvent): Boolean {
        val x = e.x / density; val y = e.y / density
        val hit = (0..2).firstOrNull { rect(it).contains(x, y) } ?: -1
        when (e.actionMasked) {
            MotionEvent.ACTION_DOWN -> { down = hit; invalidate() }
            MotionEvent.ACTION_UP -> { val d = down; down = -1; invalidate(); if (d >= 0 && d == hit) { UiSound.click(); onTap(d) } }
            MotionEvent.ACTION_CANCEL -> { down = -1; invalidate() }
        }
        return true
    }
}

/** Pause overlay (original #autoPauseOverlay: icon, message, Resume) plus Settings / Main menu shortcuts. */
class PauseView(
    context: Context,
    private val language: String,
    private val onAction: (Action) -> Unit
) : View(context) {
    enum class Action { RESUME, SETTINGS, MENU }
    private val density = resources.displayMetrics.density
    private val p = Paint(Paint.ANTI_ALIAS_FLAG)
    private var scale = 1f
    private val btns = ArrayList<Pair<Action, RectF>>()
    private var down: Action? = null
    private fun s(k: String) = MenuStrings.t(language, k)

    override fun onDraw(c: Canvas) {
        btns.clear()
        val w = width.toFloat(); val h = height.toFloat()
        scale = max(.6f, min(w / (360f * density), h / (640f * density))) * density
        val lw = w / scale; val lh = h / scale
        c.save(); c.scale(scale, scale)
        c.drawColor(Color.argb(215, 3, 6, 14))
        val pw = min(300f, lw - 48f); val ph = 330f; val px = (lw - pw) / 2f; val py = (lh - ph) / 2f
        val card = RectF(px, py, px + pw, py + ph)
        NeonUi.round(c, card, 24f, Color.rgb(8, 14, 30), Color.argb(150, 82, 247, 255), 1.5f, p)
        val cx = lw / 2f
        p.reset(); p.isAntiAlias = true; p.color = Color.rgb(10, 36, 52); c.drawCircle(cx, py + 62f, 36f, p)
        p.style = Paint.Style.STROKE; p.strokeWidth = 1.4f; p.color = NeonUi.cyan and 0x00FFFFFF or 0x88000000.toInt(); c.drawCircle(cx, py + 62f, 36f, p)
        NeonIcons.draw(c, "pause", cx, py + 62f, 34f, NeonUi.cyan, p)
        val title = s("autoPause_msg").substringBefore("—").substringBefore(" - ").trim()
        NeonUi.label(c, title, cx, py + 130f, 20f, NeonUi.text, NeonUi.black, Paint.Align.CENTER, .02f, p)

        fun button(a: Action, y: Float, label: String, primary: Boolean) {
            val r = RectF(px + 24f, y, px + pw - 24f, y + 48f); btns.add(a to r)
            val rr = if (down == a) RectF(r.left + 1f, r.top + 1f, r.right - 1f, r.bottom - 1f) else r
            if (primary) {
                p.reset(); p.isAntiAlias = true
                p.shader = LinearGradient(rr.left, 0f, rr.right, 0f, intArrayOf(NeonUi.cyan, NeonUi.purple, NeonUi.pink), null, Shader.TileMode.CLAMP)
                c.drawRoundRect(rr, 16f, 16f, p)
                NeonUi.label(c, label.uppercase(), rr.centerX(), rr.centerY() + 6f, 16f, Color.rgb(8, 12, 24), NeonUi.black, Paint.Align.CENTER, .08f, p)
            } else {
                NeonUi.round(c, rr, 16f, NeonUi.panel, NeonUi.border, 1.5f, p)
                NeonUi.label(c, label, rr.centerX(), rr.centerY() + 5f, 14.5f, NeonUi.text, NeonUi.black, Paint.Align.CENTER, 0f, p)
            }
        }
        button(Action.RESUME, py + 158f, s("autoPause_resume"), true)
        button(Action.SETTINGS, py + 218f, s("settings"), false)
        button(Action.MENU, py + 272f, s("backToMenu"), false)
        c.restore()
    }

    override fun onTouchEvent(e: MotionEvent): Boolean {
        val x = e.x / scale; val y = e.y / scale
        val hit = btns.firstOrNull { it.second.contains(x, y) }?.first
        when (e.actionMasked) {
            MotionEvent.ACTION_DOWN -> { down = hit; invalidate() }
            MotionEvent.ACTION_UP -> { val d = down; down = null; invalidate(); if (d != null && d == hit) { UiSound.click(); onAction(d) } }
            MotionEvent.ACTION_CANCEL -> { down = null; invalidate() }
        }
        return true
    }
}
