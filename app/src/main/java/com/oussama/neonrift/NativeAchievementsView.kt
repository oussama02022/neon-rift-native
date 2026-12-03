package com.oussama.neonrift

import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.RectF
import android.view.MotionEvent
import android.view.View
import kotlin.math.abs
import kotlin.math.max

/** Achievements list (wave / kills / shards / story / stars) with progress bars and shard rewards (half of the listed reward, as in the original). */
class NativeAchievementsView(context: Context, private val language: String, private val onClose: () -> Unit) : View(context) {
    private val p = Paint()
    private val rtl get() = language == "ar"
    private var scale = 1f
    private var scroll = 0f; private var maxScroll = 0f
    private class Hit(val r: RectF, val ach: AchData.Ach?)
    private val hits = ArrayList<Hit>()
    private fun s(k: String) = AchData.t(language, k)
    private fun mx(l: Float, w: Float) = if (rtl) 360f - l - w else l
    private fun al(left: Boolean) = if (left != rtl) Paint.Align.LEFT else Paint.Align.RIGHT
    private fun claimText() = if (language == "ar") "استلام" else "CLAIM"

    override fun onDraw(c: Canvas) {
        val w = width.toFloat(); val h = height.toFloat()
        scale = w / 360f; val lh = h / scale
        c.save(); c.scale(scale, scale)
        NeonUi.backdrop(c, 360f, lh, System.nanoTime() / 1e9f, p)
        hits.clear()
        val closeR = RectF(mx(20f, 40f), 24f, mx(20f, 40f) + 40f, 64f)
        NeonUi.round(c, closeR, 20f, Color.rgb(12, 20, 40), NeonUi.border, 1.2f, p)
        p.reset(); p.isAntiAlias = true; p.style = Paint.Style.STROKE; p.strokeWidth = 2.2f; p.strokeCap = Paint.Cap.ROUND; p.color = NeonUi.text
        c.drawLine(closeR.centerX() - 6f, closeR.centerY() - 6f, closeR.centerX() + 6f, closeR.centerY() + 6f, p)
        c.drawLine(closeR.centerX() + 6f, closeR.centerY() - 6f, closeR.centerX() - 6f, closeR.centerY() + 6f, p)
        hits.add(Hit(closeR, null))
        NeonUi.gradientTitle(c, s("achievements"), 180f, 52f, 24f, .08f, p)

        val top = 80f
        c.save(); c.clipRect(0f, top, 360f, lh)
        var y = top + 6f - scroll
        // finished-but-unclaimed first, then in-progress, then claimed
        val ctx = context
        val order = AchData.list.sortedBy { if (AchStore.done(ctx, it) && !AchStore.claimed(ctx, it.id)) 0 else if (!AchStore.claimed(ctx, it.id)) 1 else 2 }
        for (a in order) {
            val r = RectF(16f, y, 344f, y + 76f)
            if (r.bottom > top && r.top < lh) {
                val prog = AchStore.progress(ctx, a); val done = prog >= a.target; val claimed = AchStore.claimed(ctx, a.id)
                NeonUi.round(c, r, 14f, Color.rgb(10, 20, 36), if (claimed) Color.rgb(40, 60, 70) else a.color and 0x00FFFFFF or 0xAA000000.toInt(), 1.2f, p)
                val ix = if (rtl) r.right - 12f - 38f else r.left + 12f
                val tile = RectF(ix, r.top + 12f, ix + 38f, r.top + 50f)
                NeonUi.round(c, tile, 10f, Color.rgb(16, 30, 46), a.color and 0x00FFFFFF or 0x66000000, 1f, p)
                NeonUi.label(c, a.icon, tile.centerX(), tile.centerY() + 7f, 19f, Color.WHITE, NeonUi.bold, Paint.Align.CENTER, 0f, p)
                val tx = if (rtl) tile.left - 10f else tile.right + 10f
                NeonUi.label(c, s("ach_${a.id}_name".let { "ach_" + a.id + "_name" }), tx, r.top + 26f, 14f, if (claimed) NeonUi.slate else NeonUi.text, NeonUi.black, al(true), 0f, p)
                NeonUi.label(c, s("ach_" + a.id + "_desc"), tx, r.top + 42f, 10.5f, Color.rgb(100, 116, 139), NeonUi.bold, al(true), 0f, p)
                // progress bar
                val bl = if (rtl) r.left + 96f else tx; val br = if (rtl) tx else r.right - 96f
                val bar = RectF(minOf(bl, br), r.top + 54f, maxOf(bl, br), r.top + 62f)
                p.reset(); p.isAntiAlias = true; p.color = Color.rgb(30, 41, 59); c.drawRoundRect(bar, 4f, 4f, p)
                val f = (prog.toFloat() / a.target).coerceIn(0f, 1f)
                p.color = if (done) NeonUi.gold else a.color
                val fr = if (rtl) RectF(bar.right - bar.width() * f, bar.top, bar.right, bar.bottom) else RectF(bar.left, bar.top, bar.left + bar.width() * f, bar.bottom)
                c.drawRoundRect(fr, 4f, 4f, p)
                NeonUi.label(c, "${minOf(prog, a.target)}/${a.target}", if (rtl) bar.left - 6f else bar.right + 6f, bar.bottom + 1f, 9.5f, NeonUi.slate, NeonUi.mono, if (rtl) Paint.Align.RIGHT else Paint.Align.LEFT, 0f, p)
                // reward / claim
                val bw = 70f; val bx = if (rtl) r.left + 10f else r.right - 10f - bw
                val btn = RectF(bx, r.top + 12f, bx + bw, r.top + 36f)
                if (claimed) NeonUi.label(c, "✓", btn.centerX(), btn.centerY() + 6f, 18f, Color.rgb(77, 255, 184), NeonUi.black, Paint.Align.CENTER, 0f, p)
                else {
                    NeonUi.round(c, btn, 12f, if (done) Color.rgb(255, 176, 70) else Color.rgb(24, 30, 46), if (done) Color.rgb(255, 200, 100) else NeonUi.border, 1f, p, if (done) 0x66FF9F43.toInt() else 0)
                    val col = if (done) Color.rgb(40, 20, 0) else NeonUi.gold
                    NeonIcons.draw(c, "shard", btn.left + 14f, btn.centerY(), 12f, col, p)
                    NeonUi.label(c, if (done) "+${AchStore.reward(a)}" else "${AchStore.reward(a)}", btn.left + 24f, btn.centerY() + 5f, 13f, col, NeonUi.black, Paint.Align.LEFT, 0f, p)
                    if (done) { hits.add(Hit(btn, a)) }
                }
            }
            y += 84f
        }
        maxScroll = max(0f, y + scroll - lh + 10f)
        c.restore()
        c.restore()
    }

    private var downY = 0f; private var moved = false; private var start = 0f
    override fun onTouchEvent(e: MotionEvent): Boolean {
        when (e.actionMasked) {
            MotionEvent.ACTION_DOWN -> { downY = e.y; moved = false; start = scroll }
            MotionEvent.ACTION_MOVE -> {
                if (abs(e.y - downY) > 12f) moved = true
                if (moved) { scroll = (start - (e.y - downY) / scale).coerceIn(0f, maxScroll); invalidate() }
            }
            MotionEvent.ACTION_UP -> if (!moved) {
                val h = hits.lastOrNull { it.r.contains(e.x / scale, e.y / scale) }
                if (h != null) { if (h.ach == null) onClose() else { AchStore.claim(context, h.ach); invalidate() } }
            }
        }
        return true
    }
}
