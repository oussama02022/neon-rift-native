package com.oussama.neonrift

import android.app.UiModeManager
import android.content.Context
import android.content.res.Configuration
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.RectF
import android.view.MotionEvent
import android.view.View

/**
 * Controls help (original controlsHelp.js): device chips (phone / tablet / computer / TV / controller) and, for the chosen one,
 * a row per action with its keys. Tokens: "|" = "or", "@key" = translated text, "$key" = translated key cap, anything else = a key cap.
 * Starts on the player's own device (phone vs tablet from the screen width, TV from the UI mode).
 */
class NativeControlsView(context: Context, private val language: String, private val onClose: () -> Unit) : View(context) {
    private val p = Paint()
    private val rtl get() = language == "ar"
    private var scale = 1f
    private val closeR = RectF()
    private fun s(k: String) = ControlsStrings.t(language, k)
    private fun mx(l: Float, w: Float) = if (rtl) 360f - l - w else l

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

    private val mine: String = run {
        val ui = context.getSystemService(Context.UI_MODE_SERVICE) as? UiModeManager
        if (ui?.currentModeType == Configuration.UI_MODE_TYPE_TELEVISION) "tv"
        else if (context.resources.configuration.smallestScreenWidthDp >= 600) "tablet" else "phone"
    }
    private var sel = mine
    private val chipHits = ArrayList<Pair<RectF, String>>()
    private var scroll = 0f; private var contentH = 0f; private var downY = 0f; private var startScroll = 0f; private var dragged = false

    private fun label(spec: String): String =
        if (spec.contains('$')) Regex("\\$(\\w+)").replace(spec) { s(it.groupValues[1]) } else s(spec)

    private val mp = Paint(Paint.ANTI_ALIAS_FLAG)
    private fun tw(t: String, size: Float): Float { mp.typeface = NeonUi.bold; mp.textSize = size; return mp.measureText(t) }

    override fun onDraw(c: Canvas) {
        val w = width.toFloat(); val h = height.toFloat()
        scale = w / 360f; val lh = h / scale
        c.save(); c.scale(scale, scale)
        NeonUi.backdrop(c, 360f, lh, System.nanoTime() / 1e9f, p)
        // list area (scrolls): chips + rows + tip
        c.save(); c.clipRect(0f, 76f, 360f, lh)
        c.translate(0f, -scroll)
        chipHits.clear()
        var y = 84f
        val cw = 64f; val gap = (344f - cw * chips.size) / (chips.size - 1)
        for ((i, ch) in chips.withIndex()) {
            val x = 8f + i * (cw + gap)
            val rr = RectF(if (rtl) 360f - x - cw else x, y, (if (rtl) 360f - x - cw else x) + cw, y + 60f)
            val on = ch.first == sel
            NeonUi.round(c, rr, 12f, if (on) Color.argb(24, 82, 247, 255) else Color.rgb(14, 20, 40), if (on) NeonUi.cyan else Color.argb(34, 82, 247, 255), 1f, p, if (on) Color.argb(51, 82, 247, 255) else 0)
            NeonUi.label(c, ch.third, rr.centerX(), rr.top + 24f, 18f, Color.WHITE, NeonUi.bold, Paint.Align.CENTER, 0f, p)
            NeonUi.label(c, s("ctl_" + ch.first), rr.centerX(), rr.top + 41f, 11f, if (on) Color.WHITE else Color.rgb(174, 185, 213), NeonUi.bold, Paint.Align.CENTER, 0f, p)
            if (ch.first == mine) NeonUi.label(c, s("ctl_you"), rr.centerX(), rr.top + 54f, 8.5f, Color.rgb(255, 209, 102), NeonUi.bold, Paint.Align.CENTER, 0f, p)
            chipHits.add(RectF(rr) to ch.first)
        }
        y += 72f
        val def = maps[chips.first { it.first == sel }.second]!!
        for (row in def.rows) {
            val lbl = label(row.label)
            val textRow = row.keys.size == 1 && row.keys[0].startsWith("@")
            val rw = 344f; val left = 8f
            val keysW = rw * .6f - 12f
            // layout the key caps into lines (right-aligned, LTR order), as the flex-wrap box of the original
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
            if (textRow) {
                rowH = 50f
                val rr = RectF(left, y, left + rw, y + rowH)
                NeonUi.round(c, rr, 10f, Color.argb(8, 255, 255, 255), 0, 0f, p)
                val al = if (rtl) Paint.Align.RIGHT else Paint.Align.LEFT; val x = if (rtl) rr.right - 12f else rr.left + 12f
                NeonUi.label(c, lbl, x, y + 20f, 13f, Color.rgb(223, 230, 255), NeonUi.bold, al, 0f, p)
                NeonUi.label(c, caps[0].t, x, y + 38f, 11.5f, Color.rgb(174, 185, 213), NeonUi.bold, al, 0f, p)
            } else {
                val lines = ArrayList<MutableList<Cap>>(); var cur = ArrayList<Cap>(); var cx = 0f
                for (cp in caps) { if (cx + cp.w > keysW && cur.isNotEmpty()) { lines.add(cur); cur = ArrayList(); cx = 0f }; cur.add(cp); cx += cp.w + 4f }
                lines.add(cur)
                rowH = maxOf(36f, 12f + lines.size * 24f)
                val rr = RectF(left, y, left + rw, y + rowH)
                NeonUi.round(c, rr, 10f, Color.argb(8, 255, 255, 255), 0, 0f, p)
                val al = if (rtl) Paint.Align.RIGHT else Paint.Align.LEFT; val lx = if (rtl) rr.right - 12f else rr.left + 12f
                NeonUi.label(c, lbl, lx, rr.centerY() + 5f, 13f, Color.rgb(223, 230, 255), NeonUi.bold, al, 0f, p)
                // keys region sits at the opposite end; its lines are right-aligned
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
            val tr = RectF(8f, y + 2f, 352f, y + 46f)
            NeonUi.round(c, tr, 10f, Color.argb(18, 255, 209, 102), Color.argb(51, 255, 209, 102), 1f, p)
            val words = s(k).split(' '); var line = ""; var ty = tr.top + 17f
            val al = if (rtl) Paint.Align.RIGHT else Paint.Align.LEFT; val x = if (rtl) tr.right - 12f else tr.left + 12f
            for (wd in words) { val nl = if (line.isEmpty()) wd else "$line $wd"; if (tw(nl, 12f) > 320f && line.isNotEmpty()) { NeonUi.label(c, line, x, ty, 12f, Color.rgb(255, 209, 102), NeonUi.bold, al, 0f, p); ty += 16f; line = wd } else line = nl }
            NeonUi.label(c, line, x, ty, 12f, Color.rgb(255, 209, 102), NeonUi.bold, al, 0f, p)
            y += 54f
        }
        contentH = y + 24f
        c.restore()
        // header (fixed)
        p.reset(); p.style = Paint.Style.FILL; p.color = Color.argb(240, 4, 8, 20); c.drawRect(0f, 0f, 360f, 76f, p)
        closeR.set(mx(20f, 40f), 24f, mx(20f, 40f) + 40f, 64f)
        NeonUi.round(c, closeR, 20f, Color.rgb(12, 20, 40), NeonUi.border, 1.2f, p)
        p.reset(); p.isAntiAlias = true; p.style = Paint.Style.STROKE; p.strokeWidth = 2.2f; p.strokeCap = Paint.Cap.ROUND; p.color = NeonUi.text
        c.drawLine(closeR.centerX() - 6f, closeR.centerY() - 6f, closeR.centerX() + 6f, closeR.centerY() + 6f, p)
        c.drawLine(closeR.centerX() + 6f, closeR.centerY() - 6f, closeR.centerX() - 6f, closeR.centerY() + 6f, p)
        NeonUi.gradientTitle(c, s("ctl_title"), 180f, 52f, 22f, .06f, p)
        c.restore()
    }

    private val kin = KineticScroll(this, { scroll }, { scroll = it }, { Math.max(0f, contentH - height / scale) }, { scale })

    override fun onTouchEvent(e: MotionEvent): Boolean {
        kin.onTouch(e, dragged)
        val lx = e.x / scale; val ly = e.y / scale
        when (e.actionMasked) {
            MotionEvent.ACTION_DOWN -> { downY = e.y; startScroll = scroll; dragged = false }
            MotionEvent.ACTION_MOVE -> {
                if (Math.abs(e.y - downY) > 8f * resources.displayMetrics.density) dragged = true
                if (dragged) {
                    val maxS = Math.max(0f, contentH - height / scale)
                    scroll = (startScroll - (e.y - downY) / scale).coerceIn(0f, maxS); invalidate()
                }
            }
            MotionEvent.ACTION_UP -> if (!dragged) {
                if (closeR.contains(lx, ly)) UiSound.closeThen(onClose)
                else if (ly > 76f) chipHits.firstOrNull { it.first.contains(lx, ly + scroll) }?.let { sel = it.second; scroll = 0f; UiSound.click(); invalidate() }
            }
        }
        return true
    }
}
