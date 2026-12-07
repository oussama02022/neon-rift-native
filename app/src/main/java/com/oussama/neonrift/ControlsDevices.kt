package com.oussama.neonrift

import android.app.UiModeManager
import android.content.Context
import android.content.res.Configuration
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.RectF

/**
 * Inline "control buttons" card of the settings Controls tab (original controlsHelp.js, owner item 52): device chips and, for the chosen
 * device, one row per action with its keys. Tokens: "|" = "or", "@key" = translated text, "$key" = translated key cap, anything else = a key cap.
 */
class ControlsDevices(context: Context, private val language: String) {
    private val rtl get() = language == "ar"
    private fun s(k: String) = ControlsStrings.t(language, k)
    private class Row(val label: String, val keys: List<String>)
    private class Def(val rows: List<Row>, val tip: String? = null)
    private val arrows = listOf("▲", "▼", "◀", "▶")
    private fun r(l: String, vararg k: String) = Row(l, k.toList())
    private val maps: Map<String, Def> = mapOf(
        "touch" to Def(listOf(r("ctl_move", "@ctl_joy"), r("ctl_fire", "@ctl_t_fire"), r("ctl_nuke", "@ctl_t_nuke"), r("ctl_dash", "@ctl_t_dash"),
            r("ctl_weapon", "@ctl_t_weapon"), r("\$ctl_pause / \$ctl_stats / \$ctl_settings", "@ctl_t_icons"))),
        "desktop" to Def(listOf(r("ctl_move", "W", "A", "S", "D", "|", "▲", "▼", "◀", "▶"), r("ctl_fire", "Space", "|", "J"), r("ctl_nuke", "N", "|", "F"),
            r("ctl_dash", "K", "|", "Shift"), r("ctl_weapon", "E", "|", "Q", "|", "Tab"), r("ctl_pause", "P", "|", "Esc"), r("ctl_stats", "I", "|", "C"),
            r("ctl_settings", "O"), Row("ctl_nav", arrows), r("ctl_select", "Enter", "|", "Space"), r("ctl_back", "Esc", "|", "Backspace"))),
        "tv" to Def(listOf(Row("ctl_move", arrows), r("ctl_pause", "\$ctl_back", "|", "⏯"), Row("ctl_nav", arrows), r("ctl_select", "OK"), r("ctl_back", "\$ctl_back")), "ctl_tv_tip"),
        "pad" to Def(listOf(r("ctl_move", "L-Stick", "|", "D-Pad"), r("ctl_fire", "A", "|", "RT", "|", "RB"), r("ctl_nuke", "X"), r("ctl_dash", "LT"),
            r("ctl_weapon", "Y", "|", "LB"), r("ctl_pause", "Start"), r("ctl_stats", "Select"), r("ctl_settings", "B"), r("ctl_nav", "D-Pad", "|", "L-Stick"),
            r("ctl_select", "A"), r("ctl_back", "B", "|", "Start"))))
    private val chips = listOf(Triple("phone", "touch", "📱"), Triple("tablet", "touch", "📲"), Triple("desktop", "desktop", "🖥️"), Triple("tv", "tv", "📺"), Triple("pad", "pad", "🎮"))

    val mine: String = run {
        val ui = context.getSystemService(Context.UI_MODE_SERVICE) as? UiModeManager
        if (ui?.currentModeType == Configuration.UI_MODE_TYPE_TELEVISION) "tv"
        else if (context.resources.configuration.smallestScreenWidthDp >= 600) "tablet" else "phone"
    }

    var sel = mine
    val chipHits = ArrayList<Pair<RectF, String>>()  // in the card's content coordinates (same space as draw's y)
    private val mp = Paint(Paint.ANTI_ALIAS_FLAG)
    private fun tw(t: String, size: Float): Float { mp.typeface = NeonUi.bold; mp.textSize = size; return mp.measureText(t) }
    private fun label(spec: String): String =
        if (spec.contains('$')) Regex("\\$(\\w+)").replace(spec) { s(it.groupValues[1]) } else s(spec)

    /** Draws chips + rows inside [left, right] starting at y; returns the y after the last row. */
    fun draw(c: Canvas, p: Paint, left: Float, right: Float, y0: Float): Float {
        chipHits.clear()
        var y = y0
        val cw = 58f; val gap = 8f; val per = ((right - left + gap) / (cw + gap)).toInt().coerceAtLeast(1)
        for ((i, ch) in chips.withIndex()) {
            val col = i % per; val row = i / per
            val x = left + col * (cw + gap)
            val rx = if (rtl) right - (x - left) - cw else x
            val rr = RectF(rx, y + row * 86f, rx + cw, y + row * 86f + 78f)
            val on = ch.first == sel
            NeonUi.round(c, rr, 12f, if (on) Color.argb(24, 82, 247, 255) else Color.rgb(14, 20, 40), if (on) NeonUi.cyan else Color.argb(34, 82, 247, 255), 1f, p, if (on) Color.argb(51, 82, 247, 255) else 0)
            NeonUi.label(c, ch.third, rr.centerX(), rr.top + 30f, 20f, Color.WHITE, NeonUi.bold, Paint.Align.CENTER, 0f, p)
            NeonUi.label(c, s("ctl_" + ch.first), rr.centerX(), rr.top + 52f, 11f, if (on) Color.WHITE else Color.rgb(174, 185, 213), NeonUi.bold, Paint.Align.CENTER, 0f, p)
            if (ch.first == mine) NeonUi.label(c, s("ctl_you"), rr.centerX(), rr.top + 67f, 8.5f, Color.rgb(255, 209, 102), NeonUi.bold, Paint.Align.CENTER, 0f, p)
            chipHits.add(RectF(rr) to ch.first)
        }
        y += ((chips.size + per - 1) / per) * 86f + 6f
        val def = maps[chips.first { it.first == sel }.second]!!
        for (row in def.rows) {
            val lbl = label(row.label)
            val textRow = row.keys.size == 1 && row.keys[0].startsWith("@")
            val rw = right - left
            val keysW = rw * .6f - 12f
            class Cap(val t: String, val kind: Int, val w: Float)
            val caps = row.keys.map { k ->
                when {
                    k == "|" -> Cap("/", 1, tw("/", 11f) + 2f)
                    k.startsWith("@") -> Cap(s(k.substring(1)), 2, 0f)
                    k.startsWith("$") -> Cap(s(k.substring(1)), 0, maxOf(26f, tw(s(k.substring(1)), 12f) + 14f))
                    else -> Cap(k, 0, maxOf(26f, tw(k, 12f) + 14f))
                }
            }
            val rowH: Float
            val al = if (rtl) Paint.Align.RIGHT else Paint.Align.LEFT
            if (textRow) {
                rowH = 50f
                val rr = RectF(left, y, left + rw, y + rowH)
                NeonUi.round(c, rr, 10f, Color.argb(8, 255, 255, 255), 0, 0f, p)
                val x = if (rtl) rr.right - 12f else rr.left + 12f
                NeonUi.label(c, lbl, x, y + 20f, 13f, Color.rgb(223, 230, 255), NeonUi.bold, al, 0f, p)
                NeonUi.label(c, caps[0].t, x, y + 38f, 11.5f, Color.rgb(174, 185, 213), NeonUi.bold, al, 0f, p)
            } else {
                val lines = ArrayList<MutableList<Cap>>(); var cur = ArrayList<Cap>(); var cx = 0f
                for (cp in caps) { if (cx + cp.w > keysW && cur.isNotEmpty()) { lines.add(cur); cur = ArrayList(); cx = 0f }; cur.add(cp); cx += cp.w + 4f }
                lines.add(cur)
                rowH = maxOf(36f, 12f + lines.size * 24f)
                val rr = RectF(left, y, left + rw, y + rowH)
                NeonUi.round(c, rr, 10f, Color.argb(8, 255, 255, 255), 0, 0f, p)
                val lx = if (rtl) rr.right - 12f else rr.left + 12f
                NeonUi.label(c, lbl, lx, rr.centerY() + 5f, 13f, Color.rgb(223, 230, 255), NeonUi.bold, al, 0f, p)
                val regionRight = if (rtl) rr.left + 12f + keysW else rr.right - 12f
                var ly = rr.centerY() - lines.size * 12f
                for (line in lines) {
                    var x = regionRight - (line.sumOf { (it.w + 4f).toDouble() }.toFloat() - 4f)
                    for (cp in line) {
                        if (cp.kind == 0) {
                            val kr = RectF(x, ly + 2f, x + cp.w, ly + 22f)
                            NeonUi.round(c, kr, 6f, Color.rgb(10, 16, 32), Color.argb(85, 82, 247, 255), 1f, p)
                            NeonUi.label(c, cp.t, kr.centerX(), kr.centerY() + 4.2f, 12f, NeonUi.cyan, NeonUi.bold, Paint.Align.CENTER, 0f, p)
                        } else NeonUi.label(c, cp.t, x + cp.w / 2, ly + 16f, 11f, Color.rgb(107, 119, 153), NeonUi.bold, Paint.Align.CENTER, 0f, p)
                        x += cp.w + 4f
                    }
                    ly += 24f
                }
            }
            y += rowH + 6f
        }
        def.tip?.let { k ->
            val tr = RectF(left, y + 2f, right, y + 46f)
            NeonUi.round(c, tr, 10f, Color.argb(18, 255, 209, 102), Color.argb(51, 255, 209, 102), 1f, p)
            val words = s(k).split(' '); var line = ""; var ty = tr.top + 17f
            val al = if (rtl) Paint.Align.RIGHT else Paint.Align.LEFT; val x = if (rtl) tr.right - 12f else tr.left + 12f
            for (wd in words) { val nl = if (line.isEmpty()) wd else "$line $wd"; if (tw(nl, 12f) > right - left - 24f && line.isNotEmpty()) { NeonUi.label(c, line, x, ty, 12f, Color.rgb(255, 209, 102), NeonUi.bold, al, 0f, p); ty += 16f; line = wd } else line = nl }
            NeonUi.label(c, line, x, ty, 12f, Color.rgb(255, 209, 102), NeonUi.bold, al, 0f, p)
            y += 54f
        }
        return y
    }
}
