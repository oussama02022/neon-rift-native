package com.oussama.neonrift

import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.RectF
import android.view.MotionEvent
import android.view.View

/** Story level result (original #storyResult): title, level, three stars, reward line, Next / Retry / Menu. */
class StoryResultView(
    context: Context, private val language: String, private val level: Int, private val win: Boolean,
    private val stars: Int, private val reward: Int, private val hasNext: Boolean,
    private val onNext: () -> Unit, private val onRetry: () -> Unit, private val onMenu: () -> Unit
) : View(context) {
    private val d = resources.displayMetrics.density
    private val p = Paint(Paint.ANTI_ALIAS_FLAG)
    private fun s(k: String) = StatsStrings.t(language, k)
    private val rects = arrayOf(RectF(), RectF(), RectF())
    private var down = -1
    private var scale = 1f
    init { isClickable = true; if (win) NativeAudio.sfx("level_win") else NativeAudio.sfx("level_lose") }  // storyResult.js

    override fun onDraw(c: Canvas) {
        val w = width / d; val h = height / d
        scale = minOf(1f, h / 560f)
        c.save(); c.scale(d, d)
        p.reset(); p.color = Color.argb(235, 4, 6, 14); c.drawRect(0f, 0f, w, h, p)
        c.scale(scale, scale)
        val ww = w / scale; val top = 3f  // original #storyResult content starts at the top
        val col = if (win) Color.rgb(77, 255, 184) else Color.rgb(255, 77, 109)
        NeonUi.label(c, s(if (win) "storyLevelDone" else "storyLevelFail"), ww / 2f, top + 40f, 26f, col, NeonUi.black, Paint.Align.CENTER, if (language == "ar") 0f else .1f, p)
        NeonUi.label(c, s("levelPrefix") + level, ww / 2f, top + 68f, 14f, Color.rgb(174, 185, 213), NeonUi.bold, Paint.Align.CENTER, 0f, p)
        for (i in 1..3) {
            val on = win && stars >= i
            val cx = ww / 2f + (i - 2) * 64f
            if (on) NeonIcons.draw(c, "star", cx, top + 128f, 64f, Color.argb(70, 255, 209, 102), p)  // glow
            NeonIcons.draw(c, "star", cx, top + 128f, 54f, if (on) Color.rgb(255, 209, 102) else Color.rgb(42, 48, 80), p)
        }
        if (win) {
            val pill = RectF(ww / 2f - 40f, top + 175f, ww / 2f + 40f, top + 215f)
            NeonUi.round(c, pill, 20f, Color.rgb(12, 20, 40), Color.argb(150, 255, 209, 102), 1.4f, p)
            NeonIcons.draw(c, "gem", pill.left + 22f, pill.centerY(), 20f, NeonUi.cyan, p)
            NeonUi.label(c, "+$reward", pill.right - 22f, pill.centerY() + 6f, 17f, NeonUi.gold, NeonUi.black, Paint.Align.CENTER, 0f, p)
        } else NeonUi.label(c, "💀 " + s("story_tryAgain"), ww / 2f, top + 196f, 16f, NeonUi.slate, NeonUi.black, Paint.Align.CENTER, 0f, p)
        var y = top + 228f
        val items = ArrayList<Triple<Int, String, String>>()
        if (win && hasNext) items.add(Triple(0, s("nextLevel"), "play"))
        items.add(Triple(1, s("retry"), "undo"))
        items.add(Triple(2, s("backToMenu"), "exit"))
        for (r in rects) r.setEmpty()
        for ((idx, label, icon) in items) {
            val r = RectF(24f, y, ww - 24f, y + 48f); rects[idx].set(r)
            val primary = idx == 0
            if (primary) {
                p.reset(); p.isAntiAlias = true
                p.shader = android.graphics.LinearGradient(r.left, 0f, r.right, 0f, Color.rgb(82, 247, 255), Color.rgb(236, 72, 153), android.graphics.Shader.TileMode.CLAMP)
                c.drawRoundRect(r, 14f, 14f, p); p.shader = null
            } else NeonUi.round(c, r, 14f, Color.rgb(8, 14, 28), Color.rgb(28, 40, 62), 1f, p)
            val fg = if (primary) Color.rgb(8, 12, 24) else Color.rgb(200, 212, 235)
            val lw = p.also { it.reset(); it.textSize = 15f; it.typeface = NeonUi.black }.measureText(label)
            val ix = if (language == "ar") r.centerX() + lw / 2f + 20f else r.centerX() - lw / 2f - 20f  // icon on the start side
            NeonIcons.draw(c, icon, ix, r.centerY(), 20f, fg, p)
            NeonUi.label(c, label, r.centerX(), r.centerY() + 6f, 15f, fg, NeonUi.black, Paint.Align.CENTER, 0f, p)
            y += 58f
        }
        c.restore()
    }

    override fun onTouchEvent(e: MotionEvent): Boolean {
        val x = e.x / d / scale; val y = e.y / d / scale
        val hit = rects.indices.firstOrNull { !rects[it].isEmpty && rects[it].contains(x, y) } ?: -1
        if (e.actionMasked == MotionEvent.ACTION_DOWN) down = hit
        if (e.actionMasked == MotionEvent.ACTION_UP) { if (down >= 0 && down == hit) { UiSound.click(); when (hit) { 0 -> onNext(); 1 -> onRetry(); else -> onMenu() } }; down = -1 }
        return true
    }
}
