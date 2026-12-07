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

/** Achievements panel (original #achievementsPanel): shard pill, X / 86 summary, filter tabs with counts, cards with accent bar, claim buttons. */
class NativeAchievementsView(context: Context, private val language: String, private val onClose: () -> Unit) : View(context) {
    private val p = Paint()
    private val rtl get() = language == "ar"
    private var scale = 1f
    private var scroll = 0f; private var maxScroll = 0f
    private val kin = KineticScroll(this, { scroll }, { scroll = it }, { maxScroll }, { scale })
    private var filter = "all"
    private class Hit(val kind: Int, val r: RectF, val ach: AchData.Ach? = null, val f: String = "") // 0 close, 1 claim, 2 tab, 3 claim all
    private val hits = ArrayList<Hit>()
    private fun s(k: String) = AchData.t(language, k)
    private fun mx(l: Float, w: Float) = if (rtl) 360f - l - w else l
    private fun al() = if (rtl) Paint.Align.RIGHT else Paint.Align.LEFT
    private fun dim(c: Int, a: Float) = Color.argb((a * 255).toInt(), Color.red(c), Color.green(c), Color.blue(c))
    private val gold = Color.rgb(255, 209, 102)

    private fun state(c: Context, a: AchData.Ach) = if (AchStore.claimed(c, a.id)) 2 else if (AchStore.done(c, a)) 0 else 1 // 0 ready, 1 progress, 2 claimed
    private fun list(c: Context, f: String): List<AchData.Ach> {
        var l = AchData.list.toList()
        l = when (f) {
            "completed" -> l.filter { state(c, it) == 0 }
            "claimed" -> l.filter { state(c, it) == 2 }
            "in_progress" -> l.filter { state(c, it) == 1 }
            else -> l
        }
        return l.sortedWith(compareBy<AchData.Ach>({ state(c, it) }, { it.category }, { it.target }))
    }

    override fun onDraw(c: Canvas) {
        val w = width.toFloat(); val h = height.toFloat()
        scale = w / 360f; val lh = h / scale
        c.save(); c.scale(scale, scale)
        NeonUi.backdrop(c, 360f, lh, System.nanoTime() / 1e9f, p)
        hits.clear()
        val ctx = context
        val ready = AchData.list.count { state(ctx, it) == 0 }; val claimed = AchData.list.count { state(ctx, it) == 2 }
        val closeR = RectF(mx(10f, 44f), 12f, mx(10f, 44f) + 44f, 56f)
        NeonUi.round(c, closeR, 22f, Color.rgb(12, 20, 40), NeonUi.border, 1.2f, p)
        p.reset(); p.isAntiAlias = true; p.style = Paint.Style.STROKE; p.strokeWidth = 2.2f; p.strokeCap = Paint.Cap.ROUND; p.color = NeonUi.text
        c.drawLine(closeR.centerX() - 6f, closeR.centerY() - 6f, closeR.centerX() + 6f, closeR.centerY() + 6f, p)
        c.drawLine(closeR.centerX() + 6f, closeR.centerY() - 6f, closeR.centerX() - 6f, closeR.centerY() + 6f, p)
        hits.add(Hit(0, closeR))
        val pillX = if (rtl) 10f else 360f - 10f - 78f
        val pill = RectF(pillX, 12f, pillX + 78f, 56f)
        NeonUi.round(c, pill, 16f, Color.rgb(14, 22, 44), Color.argb(110, 255, 209, 102), 1.2f, p)
        NeonIcons.draw(c, "shard", pill.left + 20f, pill.centerY(), 14f, gold, p)
        NeonUi.label(c, MetaStore.shards(ctx).toString(), pill.left + 34f, pill.centerY() + 5f, 14f, gold, NeonUi.mono, Paint.Align.LEFT, 0f, p)
        NeonUi.label(c, s("achievements"), 180f, 34f, 20f, gold, NeonUi.black, Paint.Align.CENTER, .06f, p)
        p.reset(); p.isAntiAlias = true; p.color = gold; c.drawRoundRect(RectF(166f, 41f, 194f, 43f), 1f, 1f, p)
        // summary
        val sum = RectF(10f, 68f, 350f, 124f)
        NeonUi.round(c, sum, 18f, Color.rgb(10, 16, 34), Color.rgb(28, 40, 66), 1.2f, p)
        val inner = RectF(sum.left + 10f, sum.top + 10f, sum.right - 10f, sum.bottom - 10f)
        NeonUi.round(c, inner, 12f, Color.rgb(12, 20, 42), Color.rgb(30, 44, 70), 1f, p)
        NeonIcons.draw(c, "check", 130f, inner.centerY(), 16f, Color.rgb(77, 255, 184), p)
        NeonUi.label(c, "$claimed / ${AchData.list.size}", 150f, inner.centerY() + 6f, 16f, Color.rgb(174, 185, 213), NeonUi.mono, Paint.Align.LEFT, 0f, p)
        var y0 = 134f
        if (ready > 0) {
            val btn = RectF(10f, y0, 350f, y0 + 36f)
            NeonUi.round(c, btn, 14f, Color.rgb(255, 176, 70), Color.argb(150, 255, 200, 100), 1f, p, 0x55FF9F43)
            NeonUi.label(c, "🎁 ${s("ach_claim_all")} ($ready)", 180f, btn.centerY() + 5f, 14f, Color.rgb(40, 20, 0), NeonUi.black, Paint.Align.CENTER, 0f, p)
            hits.add(Hit(3, btn)); y0 += 44f
        }
        // tabs
        val tabs = listOf("all" to "ach_tab_all", "completed" to "ach_tab_completed", "in_progress" to "ach_tab_progress", "claimed" to "ach_tab_claimed")
        val tc = RectF(10f, y0, 350f, y0 + 64f)
        NeonUi.round(c, tc, 18f, Color.rgb(6, 10, 22), Color.rgb(28, 40, 66), 1.2f, p)
        val tw = (tc.width() - 12f) / 4f
        tabs.forEachIndexed { i, (f, key) ->
            val x = if (rtl) tc.right - 6f - (i + 1) * tw else tc.left + 6f + i * tw
            val r = RectF(x, tc.top + 6f, x + tw, tc.bottom - 6f)
            val on = filter == f
            if (on) NeonUi.round(c, r, 13f, Color.rgb(24, 22, 30), gold, 1.4f, p, 0x44FFD166) 
            NeonUi.label(c, s(key), r.centerX(), r.top + 22f, 10.5f, if (on) Color.WHITE else Color.rgb(122, 136, 165), NeonUi.black, Paint.Align.CENTER, 0f, p)
            val cnt = list(ctx, f).size.toString()
            val chip = RectF(r.centerX() - 14f, r.top + 30f, r.centerX() + 14f, r.top + 46f)
            NeonUi.round(c, chip, 8f, Color.rgb(24, 32, 52), Color.TRANSPARENT, 0f, p)
            NeonUi.label(c, cnt, chip.centerX(), chip.centerY() + 4f, 10f, if (on) gold else Color.rgb(122, 136, 165), NeonUi.mono, Paint.Align.CENTER, 0f, p)
            hits.add(Hit(2, r, null, f))
        }
        val top = tc.bottom + 12f
        val card = RectF(10f, top, 350f, lh - 10f)
        NeonUi.round(c, card, 20f, Color.rgb(9, 15, 32), Color.rgb(30, 40, 70), 1.2f, p)
        c.save(); c.clipRect(card.left + 4f, card.top + 4f, card.right - 4f, card.bottom - 4f)
        var y = card.top + 10f - scroll
        val items = list(ctx, filter)
        if (items.isEmpty()) {
            EmojiIcons.draw(c, "🏆", 180f, card.top + 70f, 40f, p)
            NeonUi.label(c, s("ach_empty"), 180f, card.top + 120f, 13f, Color.rgb(122, 136, 165), NeonUi.bold, Paint.Align.CENTER, 0f, p)
        }
        for (a in items) {
            val st = state(ctx, a); val prog = AchStore.progress(ctx, a)
            val bar = st == 1 && a.target > 1
            val hh = if (bar) 112f else 92f
            val r = RectF(card.left + 10f, y, card.right - 10f, y + hh)
            if (r.bottom > card.top && r.top < card.bottom) {
                val ga = if (st == 2) .6f else 1f
                NeonUi.round(c, r, 16f, Color.rgb(10, 18, 38), dim(a.color, .28f * ga), 1.2f, p, if (st == 0) dim(a.color, .25f) else 0)
                p.reset(); p.isAntiAlias = true; p.color = dim(a.color, ga)
                c.drawRoundRect(if (rtl) RectF(r.right - 4f, r.top + 10f, r.right, r.bottom - 10f) else RectF(r.left, r.top + 10f, r.left + 4f, r.bottom - 10f), 2f, 2f, p)
                val ix = if (rtl) r.right - 16f - 48f else r.left + 16f
                val tile = RectF(ix, r.centerY() - 24f, ix + 48f, r.centerY() + 24f)
                NeonUi.round(c, tile, 14f, dim(a.color, .14f), dim(a.color, .4f * ga), 1f, p)
                EmojiIcons.draw(c, a.icon, tile.centerX(), tile.centerY(), 26f, p)
                val tx = if (rtl) tile.left - 12f else tile.right + 12f
                val rightEdge = if (rtl) tx else r.right - 14f; val leftEdge = if (rtl) r.left + 14f else tx
                NeonUi.label(c, s("ach_" + a.id + "_name"), tx, r.top + 28f, 15f, if (st == 2) NeonUi.slate else NeonUi.text, NeonUi.black, al(), 0f, p)
                NeonUi.label(c, s("ach_" + a.id + "_desc"), tx, r.top + 46f, 11.5f, Color.rgb(122, 136, 165), NeonUi.bold, al(), 0f, p)
                var by = r.top + 52f
                if (bar) {
                    val b = RectF(leftEdge, by, rightEdge, by + 6f)
                    p.reset(); p.isAntiAlias = true; p.color = Color.argb(150, 5, 8, 20); c.drawRoundRect(b, 3f, 3f, p)
                    val f = (prog.toFloat() / a.target).coerceIn(0f, 1f)
                    if (f > 0f) { p.color = a.color; c.drawRoundRect(if (rtl) RectF(b.right - b.width() * f, b.top, b.right, b.bottom) else RectF(b.left, b.top, b.left + b.width() * f, b.bottom), 3f, 3f, p) }
                    by += 18f
                } else by += 4f
                val ptxt = if (a.target > 1) "${minOf(prog, a.target)} / ${a.target}" else if (st != 1) "✓" else "0 / 1"
                NeonUi.label(c, ptxt, tx, by + 6f, 11.5f, Color.rgb(100, 116, 139), NeonUi.mono, al(), 0f, p)
                val rwd = AchStore.reward(a).toString()
                val rx = if (rtl) r.left + 14f else r.right - 14f
                if (st == 0) {
                    val btn = RectF(if (rtl) r.left + 12f else r.right - 12f - 86f, r.bottom - 38f, (if (rtl) r.left + 12f else r.right - 12f - 86f) + 86f, r.bottom - 12f)
                    NeonUi.round(c, btn, 12f, Color.rgb(255, 176, 70), Color.argb(150, 255, 200, 100), 1f, p, 0x55FF9F43)
                    NeonUi.label(c, "🎁 +$rwd 💎", btn.centerX(), btn.centerY() + 4f, 12f, Color.rgb(40, 20, 0), NeonUi.black, Paint.Align.CENTER, 0f, p)
                    hits.add(Hit(1, btn, a))
                } else if (st == 2) {
                    NeonUi.label(c, "✓ " + s("ach_claimed"), rx, r.bottom - 18f, 11f, Color.rgb(77, 255, 184), NeonUi.black, if (rtl) Paint.Align.LEFT else Paint.Align.RIGHT, 0f, p)
                } else {
                    NeonUi.label(c, rwd, if (rtl) rx + 18f else rx - 18f, by + 6f, 13f, gold, NeonUi.mono, if (rtl) Paint.Align.LEFT else Paint.Align.RIGHT, 0f, p)
                    NeonIcons.draw(c, "gem", if (rtl) rx + 8f else rx - 8f, by + 2f, 13f, NeonUi.cyan, p)
                }
            }
            y += hh + 10f
        }
        maxScroll = max(0f, y + scroll - (card.bottom - 10f))
        c.restore()
        c.restore()
    }

    private var downY = 0f; private var moved = false; private var start = 0f
    override fun onTouchEvent(e: MotionEvent): Boolean {
        kin.onTouch(e, moved)
        when (e.actionMasked) {
            MotionEvent.ACTION_DOWN -> { downY = e.y; moved = false; start = scroll }
            MotionEvent.ACTION_MOVE -> {
                if (abs(e.y - downY) > 12f) moved = true
                if (moved) { scroll = (start - (e.y - downY) / scale).coerceIn(0f, maxScroll); invalidate() }
            }
            MotionEvent.ACTION_UP -> if (!moved) {
                val h = hits.lastOrNull { it.r.contains(e.x / scale, e.y / scale) } ?: return true
                if (h.kind != 0) UiSound.click()
                when (h.kind) {
                    0 -> UiSound.closeThen(onClose)
                    1 -> { AchStore.claim(context, h.ach!!); UiSound.achievement(); invalidate() }
                    2 -> { filter = h.f; scroll = 0f; invalidate() }
                    3 -> { AchData.list.filter { state(context, it) == 0 }.forEach { AchStore.claim(context, it) }; UiSound.achievement(); invalidate() }
                }
            }
        }
        return true
    }
}
