package com.oussama.neonrift

import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.LinearGradient
import android.graphics.Paint
import android.graphics.RadialGradient
import android.graphics.RectF
import android.graphics.Shader
import android.graphics.Typeface
import android.view.MotionEvent
import android.view.View
import java.util.Calendar
import java.util.TimeZone
import java.util.UUID

/** One generated daily challenge (a line of the native Challenges.h dump: id|type|secondary|double|difficulty|reward|modifier|goals|params|enemies|bosses). */
class DailyItem(val line: String) {
    private val f = line.split("|")
    val id get() = f[0]
    val type get() = f[1]
    val secondary get() = f[2]
    val isDouble get() = f[3] == "1"
    val difficulty get() = f[4]
    val reward get() = f[5].toIntOrNull() ?: 0
    val modifier get() = f[6]
    /** (goal type, target) */
    val goals: List<Pair<String, Int>> get() = f[7].split(",").filter { it.contains(":") }.map { it.substringBefore(":") to (it.substringAfter(":").toDoubleOrNull() ?: 0.0).toInt() }
}

/** Daily challenges (js/core/challenges.js generator in C++, state in state.dailyChallenges): 3 per UTC day, completion flags, 3/3 bonus, streak. */
object DailyChallenges {
    private const val BONUS = 30
    private fun p(c: Context) = c.getSharedPreferences("neon_challenge", Context.MODE_PRIVATE)
    private fun cal(offsetDays: Int = 0) = Calendar.getInstance(TimeZone.getTimeZone("UTC")).apply { add(Calendar.DAY_OF_MONTH, offsetDays) }
    private fun dateKey(c: Calendar) = c.get(Calendar.YEAR) * 10000 + (c.get(Calendar.MONTH) + 1) * 100 + c.get(Calendar.DAY_OF_MONTH)
    fun today() = dateKey(cal())
    private fun uuid(c: Context) = p(c).getString("uuid", null) ?: UUID.randomUUID().toString().also { p(c).edit().putString("uuid", it).apply() }
    private fun hash(s: String): Long { var h = 5381; for (ch in s) { h = ((h shl 5) + h) + ch.code; h = h and 0x7fffffff }; return h.toLong() }

    /** Today's three challenges; generated once per day and kept (the generator remembers the previous values to vary them). */
    fun list(c: Context): List<DailyItem> {
        val d = today()
        var text = p(c).getString("gen_$d", null)
        if (text == null) {
            val seed = d.toLong() * 1000000L + hash(uuid(c)) % 1000000L
            val out = try { NativePlatform.nativeChallengeGenerate(seed, p(c).getString("last", "") ?: "") } catch (e: Throwable) { "" }
            val lines = out.split("\n").filter { it.isNotBlank() && !it.startsWith("LAST|") }
            if (lines.isEmpty()) return emptyList()
            val last = out.split("\n").firstOrNull { it.startsWith("LAST|") }?.substringAfter("|") ?: ""
            text = lines.joinToString("\n")
            p(c).edit().putString("gen_$d", text).putString("last", last).apply()
        }
        return text.split("\n").filter { it.isNotBlank() }.map { DailyItem(it) }
    }

    fun done(c: Context, id: String) = p(c).getBoolean("done_${today()}_$id", false)
    fun doneCount(c: Context) = list(c).count { done(c, it.id) }
    fun streak(c: Context) = p(c).getInt("streak", 0)
    fun bestStreak(c: Context) = p(c).getInt("best_streak", 0)

    /** Marks a challenge complete and pays it (+30 when the third one is finished). Returns shards granted (0 when already paid). */
    fun complete(c: Context, item: DailyItem): Int {
        if (done(c, item.id)) return 0
        val d = today()
        val e = p(c).edit().putBoolean("done_${d}_${item.id}", true)
        var paid = item.reward
        if (p(c).getInt("last_done_day", 0) != d) {  // first completion of the day: streak
            val yesterday = dateKey(cal(-1))
            val s = if (p(c).getInt("last_done_day", 0) == yesterday) streak(c) + 1 else 1
            e.putInt("streak", s).putInt("last_done_day", d).putInt("best_streak", maxOf(s, bestStreak(c)))
        }
        e.apply()
        if (doneCount(c) >= 3 && !p(c).getBoolean("bonus_$d", false)) { p(c).edit().putBoolean("bonus_$d", true).apply(); paid += BONUS }
        MetaStore.addShards(c, paid)
        return paid
    }
}

object DailyText {
    private val icons = mapOf("survival" to "⏱️", "kills" to "⚔️", "boss_rush" to "👑", "rounds" to "🌊", "no_damage" to "🛡️", "shards" to "💎")
    private val modIcons = mapOf("xp_boost" to "📚", "shard_boost" to "💎", "fast_enemies" to "💨", "tank_enemies" to "🛡️", "rush" to "⚡", "glass_cannon" to "🔴", "bonus_shards" to "🎁", "one_life" to "💀")
    private val goalKeys = mapOf("time" to "dc_seconds", "kills" to "dc_kills", "bosses" to "dc_bosses", "rounds" to "dc_rounds", "no_damage_rounds" to "dc_rounds_no_damage", "shards" to "dc_diff_easy")
    fun icon(t: String) = icons[t] ?: "🎯"
    fun typeName(t: String, lang: String) = ChallengeStrings.t(lang, "dct_$t")
    fun title(i: DailyItem, lang: String) = if (i.isDouble) ChallengeStrings.t(lang, "dct_double") + ": " + typeName(i.type, lang) + " + " + typeName(i.secondary, lang) else typeName(i.type, lang)
    fun modifier(m: String, lang: String) = if (m.isEmpty()) "" else (modIcons[m] ?: "") + " " + ChallengeStrings.t(lang, "mod_$m")
    /** "60 sec" / "50 kills" / "3 bosses" / "5 rounds" ... (units from the original dc_* keys). */
    fun goal(g: Pair<String, Int>, lang: String) = if (g.first == "shards") "💎 ${g.second}" else "${g.second} " + ChallengeStrings.t(lang, goalKeys[g.first] ?: "dc_kills")
    fun diffName(d: String, lang: String) = ChallengeStrings.t(lang, "dc_diff_$d").uppercase()
    fun diffColor(d: String) = when (d) { "easy" -> Color.rgb(77, 255, 184); "medium" -> Color.rgb(255, 209, 102); else -> Color.rgb(255, 77, 109) }
}

/**
 * Daily challenge screen, ported literally from js/ui/dailyChallengeUI.js (dailyChallengeRender, start bar) and css/panels.css §15 / dailyChallenges.css:
 * gold-tinted panel, 3-box streak bar, scrolling body of big cards (gold reward banner, icon box + chips, coloured title, description, goal rows,
 * modifier row, DOUBLE badge, selected/completed marks) and the floating green start bar. Sizes are CSS px (design width 360).
 */
class NativeChallengeView(context: Context, private val language: String, private val onPlay: (DailyItem) -> Unit, private val onClose: () -> Unit) : View(context) {
    private val p = Paint()
    private val rtl get() = language == "ar"
    private var scale = 1f
    private val closeHit = RectF()
    private val cardHits = ArrayList<Pair<RectF, DailyItem>>()
    private var sel = ""  // _dcSelectedId: tapping a card selects it, the floating bar starts it
    private val startHit = RectF()
    private val items = DailyChallenges.list(context)
    private var scroll = 0f; private var maxScroll = 0f
    private val kin = KineticScroll(this, { scroll }, { scroll = it }, { maxScroll }, { scale })
    private var downY = 0f; private var moved = false; private var start = 0f
    private val bodyHit = RectF()

    private val gold = Color.rgb(255, 209, 102)
    private val green = Color.rgb(77, 255, 184)
    private val dim = Color.rgb(135, 147, 177)      // --dim
    private val soft = Color.rgb(174, 185, 213)     // #aeb9d5
    private fun hex(v: Int) = 0xFF000000.toInt() or v
    private fun a(c: Int, f: Float) = Color.argb((f * 255).toInt().coerceIn(0, 255), Color.red(c), Color.green(c), Color.blue(c))
    private val typeColor = mapOf("survival" to 0x52f7ff, "kills" to 0xff4d6d, "boss_rush" to 0xffd166, "rounds" to 0x4dffb8, "no_damage" to 0xa0d8ff, "shards" to 0x9b6cff)
    private val modColor = mapOf("xp_boost" to 0x52f7ff, "shard_boost" to 0x9b6cff, "fast_enemies" to 0xff6ec7, "tank_enemies" to 0xa0d8ff, "rush" to 0xffd166,
        "glass_cannon" to 0xff4d6d, "bonus_shards" to 0x4dffb8, "one_life" to 0xff0033)
    private val modIcon = mapOf("xp_boost" to "📚", "shard_boost" to "💎", "fast_enemies" to "💨", "tank_enemies" to "🛡️", "rush" to "⚡",
        "glass_cannon" to "🔴", "bonus_shards" to "🎁", "one_life" to "💀")
    private val goalIcon = mapOf("time" to "⏱️", "kills" to "⚔️", "bosses" to "👑", "rounds" to "🌊", "shards" to "💎", "no_damage_rounds" to "🛡️")
    private fun d(k: String) = DcDescStrings.t(language, k)
    private fun mx(l: Float, w: Float) = if (rtl) 360f - l - w else l

    private fun textW(t: String, size: Float, tf: Typeface, spacing: Float = 0f): Float { p.reset(); p.textSize = size; p.typeface = tf; p.letterSpacing = spacing; return p.measureText(t) }
    private fun wrap(t: String, maxW: Float, size: Float): List<String> {
        val out = ArrayList<String>(); var line = ""
        for (w in t.split(" ")) {
            val cand = if (line.isEmpty()) w else "$line $w"
            if (textW(cand, size, NeonUi.bold) > maxW && line.isNotEmpty()) { out.add(line); line = w } else line = cand
        }
        if (line.isNotEmpty()) out.add(line); return out
    }
    private fun fillGrad(c: Canvas, r: RectF, rad: Float, x0: Float, y0: Float, x1: Float, y1: Float, c0: Int, c1: Int) {
        p.reset(); p.isAntiAlias = true; p.shader = LinearGradient(x0, y0, x1, y1, c0, c1, Shader.TileMode.CLAMP); c.drawRoundRect(r, rad, rad, p); p.shader = null
    }
    private fun stroke(c: Canvas, r: RectF, rad: Float, col: Int, sw: Float) {
        p.reset(); p.isAntiAlias = true; p.style = Paint.Style.STROKE; p.strokeWidth = sw; p.color = col; c.drawRoundRect(r, rad, rad, p)
    }
    private fun glowRect(c: Canvas, r: RectF, rad: Float, col: Int, blur: Float) {
        p.reset(); p.isAntiAlias = true; p.color = Color.TRANSPARENT; p.setShadowLayer(blur, 0f, 0f, col); p.style = Paint.Style.FILL
        p.color = a(col, .01f); c.drawRoundRect(r, rad, rad, p); p.clearShadowLayer()
    }
    private fun chip(c: Canvas, text: String, endSide: Boolean, edge: Float, top: Float, col: Int, bg: Int, border: Int, bw: Float): Float {
        val w = textW(text, 10f, NeonUi.black) + 20f; val h = 20f
        val r = if (endSide) RectF(edge, top, edge + w, top + h) else RectF(edge - w, top, edge, top + h)
        NeonUi.round(c, r, 7f, bg, border, bw, p)
        NeonUi.label(c, text, r.centerX(), r.centerY() + 3.5f, 10f, col, NeonUi.black, Paint.Align.CENTER, 0f, p)
        return w
    }

    override fun onDraw(c: Canvas) {
        val w = width.toFloat(); val h = height.toFloat()
        scale = w / 360f; val lh = h / scale
        c.save(); c.scale(scale, scale)
        // panel background: dark base, gold glow at the top (--sig #ffd166) and a faint grid fading downwards
        c.drawColor(Color.rgb(5, 8, 15))
        p.reset(); p.isAntiAlias = true
        p.shader = RadialGradient(180f, -40f, 330f, 0x33FFD166, Color.TRANSPARENT, Shader.TileMode.CLAMP); c.drawRect(0f, 0f, 360f, lh, p); p.shader = null
        p.style = Paint.Style.STROKE; p.strokeWidth = 1f
        var gx = 0f; while (gx < 360f) { p.color = 0x08FFFFFF; c.drawLine(gx, 0f, gx, lh * .6f, p); gx += 34f }
        var gy = 0f; while (gy < lh * .6f) { p.color = (((1f - gy / (lh * .6f)) * 8f).toInt() shl 24) or 0x00FFFFFF; c.drawLine(0f, gy, 360f, gy, p); gy += 34f }

        val sel = items.firstOrNull { it.id == sel }
        // ---- appbar: close button | title | (empty) ----
        val ay = 14f
        closeHit.set(mx(12f, 48f), ay, mx(12f, 48f) + 48f, ay + 48f)
        NeonUi.round(c, closeHit, 24f, Color.rgb(10, 18, 38), NeonUi.border, 1.5f, p)
        p.reset(); p.isAntiAlias = true; p.style = Paint.Style.STROKE; p.strokeWidth = 2.4f; p.strokeCap = Paint.Cap.ROUND; p.color = NeonUi.slate
        c.drawLine(closeHit.centerX() - 5.5f, closeHit.centerY() - 5.5f, closeHit.centerX() + 5.5f, closeHit.centerY() + 5.5f, p)
        c.drawLine(closeHit.centerX() + 5.5f, closeHit.centerY() - 5.5f, closeHit.centerX() - 5.5f, closeHit.centerY() + 5.5f, p)
        val title = ChallengeStrings.t(language, "dc_title").uppercase()
        p.reset(); p.isAntiAlias = true; p.typeface = NeonUi.black; p.textSize = 20f; p.letterSpacing = .1f; p.textAlign = Paint.Align.CENTER
        p.setShadowLayer(14f, 0f, 0f, 0x66FFD166); p.color = gold; c.drawText(title, 180f, ay + 27f, p); p.clearShadowLayer()
        p.reset(); p.isAntiAlias = true; p.color = a(gold, .8f); c.drawRoundRect(RectF(165f, ay + 35f, 195f, ay + 37f), 1f, 1f, p)
        NeonUi.label(c, DcBarStrings.t(language, "dc_sub"), 180f, ay + 66f, 11f, dim, NeonUi.bold, Paint.Align.CENTER, .05f, p)
        // ---- dc-streak-bar ----
        val cal = java.util.Calendar.getInstance(java.util.TimeZone.getTimeZone("UTC")); val now = cal.timeInMillis
        cal.set(java.util.Calendar.HOUR_OF_DAY, 0); cal.set(java.util.Calendar.MINUTE, 0); cal.set(java.util.Calendar.SECOND, 0); cal.set(java.util.Calendar.MILLISECOND, 0); cal.add(java.util.Calendar.DAY_OF_MONTH, 1)
        val left = ((cal.timeInMillis - now) / 1000).coerceAtLeast(0)
        val tl = "%02d:%02d:%02d".format(left / 3600, left / 60 % 60, left % 60)
        val bar = RectF(12f, ay + 80f, 348f, ay + 80f + 72f)
        fillGrad(c, bar, 16f, bar.left, bar.top, bar.right, bar.bottom, 0x22FFD166, 0xFF0A1226.toInt())
        NeonUi.round(c, RectF(bar), 16f, Color.TRANSPARENT, 0x55FFD166, 1.5f, p)
        val labs = arrayOf("dc_streak", "dc_best_streak", "dc_time_left")
        val vals = arrayOf(DailyChallenges.streak(context).toString(), DailyChallenges.bestStreak(context).toString(), tl)
        val iw = (bar.width() - 24f - 16f) / 3f
        for (k in 0 until 3) {
            val col = if (rtl) 2 - k else k
            val ix = bar.left + 12f + col * (iw + 8f)
            val ir = RectF(ix, bar.top + 12f, ix + iw, bar.bottom - 12f)
            p.reset(); p.isAntiAlias = true; p.color = 0x66050810; c.drawRoundRect(ir, 10f, 10f, p)
            NeonUi.label(c, DcBarStrings.t(language, labs[k]).uppercase(), ir.centerX(), ir.top + 15f, 9.5f, dim, NeonUi.black, Paint.Align.CENTER, .05f, p)
            p.reset(); p.isAntiAlias = true; p.typeface = NeonUi.mono; p.textSize = 17f; p.textAlign = Paint.Align.CENTER; p.color = gold; p.letterSpacing = if (k == 2) .08f else 0f
            p.setShadowLayer(8f, 0f, 0f, 0x55FFD166); c.drawText(vals[k], ir.centerX(), ir.bottom - 8f, p); p.clearShadowLayer()
        }
        // ---- panel-body (scrolling cards) ----
        val barH = if (sel != null) 125f else 0f
        val bodyBottom = lh - 12f - (if (sel != null) barH + 16f + 12f else 0f)
        val body = RectF(12f, bar.bottom + 12f, 348f, bodyBottom)
        bodyHit.set(body)
        fillGrad(c, body, 20f, 0f, body.top, 0f, body.bottom, 0xCC0A1226.toInt(), 0xCC070D1C.toInt())
        c.save(); c.clipRect(body.left + 1f, body.top + 1f, body.right - 1f, body.bottom - 1f)
        cardHits.clear()
        var y = body.top + 14f - scroll
        val cl = body.left + 12f; val cr = body.right - 12f; val cw = cr - cl
        val pad = 16f
        val innerL = cl + 2f + pad; val innerR = cr - 2f - pad; val innerW = innerR - innerL
        val start0 = if (rtl) innerR else innerL     // start edge of the content (flex-start)
        val dir = if (rtl) -1f else 1f
        if (items.isEmpty()) NeonUi.label(c, "—", 180f, y + 80f, 14f, dim, NeonUi.bold, Paint.Align.CENTER, 0f, p)
        for (it in items) {
            val done = DailyChallenges.done(context, it.id)
            val selected = sel?.id == it.id
            val dbl = it.isDouble
            val cardCol = hex(if (dbl) 0xff00ff else (typeColor[it.type] ?: 0x52f7ff))
            val diffCol = DailyText.diffColor(it.difficulty)
            val border = if (selected || done) green else if (dbl) 0x4Dff00ff else 0x14FFFFFF
            // --- measure the card height with the same constants used below ---
            val descLines = wrap(d(if (dbl) "dct_double_desc" else "dct_${it.type}_desc"), innerW, 12f)
            val modTxt = it.modifier
            var hgt = 2f + pad + 62f + 10f + 52f + 10f + 22f + 10f + descLines.size * 18f
            hgt += it.goals.size * (10f + 6f + 43f)
            if (modTxt.isNotEmpty()) hgt += 10f + 6f + 48f
            hgt += pad + 2f
            val r = RectF(cl, y, cr, y + hgt)
            if (r.bottom > body.top && r.top < body.bottom) {
                fillGrad(c, r, 18f, r.left, r.top, r.right, r.bottom, 0xFF0A0F1E.toInt(), 0xFF050814.toInt())
                if (selected) glowRect(c, r, 18f, 0x6636ffb8.toInt() and 0x66FFFFFF or 0x004DFFB8, 22f) else if (dbl) glowRect(c, r, 18f, 0x55FF00FF, 16f)
                c.save(); c.clipRect(r)
                p.reset(); p.isAntiAlias = true; p.color = if (done) green else cardCol; c.drawRect(r.right - 4f, r.top, r.right, r.bottom, p)  // side bar (right: 0)
                c.restore()
                stroke(c, r, 18f, border, 2f)
                var yy = r.top + 2f + pad
                // reward banner
                val rb = RectF(r.left + 2f + pad, yy, r.right - 2f - pad, yy + 62f)
                fillGrad(c, rb, 14f, rb.left, rb.top, rb.right, rb.bottom, 0xFF1A1208.toInt(), 0xFF0A0800.toInt())
                glowRect(c, rb, 14f, 0x80FFD166.toInt(), 20f)
                stroke(c, rb, 14f, gold, 3f)
                val rwT = "+" + it.reward; val shT = d("shards")
                val wN = textW(rwT, 30f, NeonUi.mono, .07f); val wS = textW(shT, 13f, NeonUi.black)
                val total = 28f + 10f + wN + 10f + wS; var cx0 = rb.centerX() + (if (rtl) total / 2f else -total / 2f)
                val cyb = rb.centerY()
                fun adv(wd: Float) { cx0 += dir * wd }
                EmojiIcons.draw(c, "💎", cx0 + dir * 14f, cyb, 28f, p); adv(28f + 10f)
                p.reset(); p.isAntiAlias = true; p.typeface = NeonUi.mono; p.textSize = 30f; p.letterSpacing = .07f; p.color = gold; p.textAlign = Paint.Align.LEFT
                p.setShadowLayer(14f, 0f, 0f, 0x99FFD166.toInt())
                c.drawText(rwT, if (rtl) cx0 - wN else cx0, cyb + 10f, p); p.clearShadowLayer(); adv(wN + 10f)
                NeonUi.label(c, shT, if (rtl) cx0 - wS else cx0, cyb + 5f, 13f, a(gold, .8f), NeonUi.black, Paint.Align.LEFT, 0f, p)
                yy += 62f + 10f
                // icon box + chips
                val ibx = if (rtl) innerR - 52f else innerL
                val ib = RectF(ibx, yy, ibx + 52f, yy + 52f)
                fillGrad(c, ib, 14f, ib.left, ib.top, ib.right, ib.bottom, 0xFF0A1230.toInt(), 0xFF050814.toInt())
                glowRect(c, ib, 14f, a(cardCol, .5f), 12f)
                stroke(c, ib, 14f, cardCol, 2f)
                EmojiIcons.draw(c, if (dbl) "✨" else DailyText.icon(it.type), ib.centerX(), ib.centerY(), 26f, p)
                // chips (flex-end side): difficulty first, then the type label
                var ex = if (rtl) innerL else innerR     // end edge
                val cyTop = yy + 16f
                val dName = DailyText.diffName(it.difficulty, language)
                val wd1 = textW(dName, 10f, NeonUi.black) + 20f
                val typeLbl = if (dbl) DailyText.typeName(it.type, language) + " + " + DailyText.typeName(it.secondary, language) else DailyText.typeName(it.type, language)
                val wd2 = textW(typeLbl, 10f, NeonUi.black) + 20f
                // in the original DOM order (difficulty, type) with justify-content:flex-end
                val total2 = wd1 + 5f + wd2
                val x0 = if (rtl) innerL else innerR - total2
                val firstLeft = if (rtl) x0 + wd2 + 5f else x0     // in RTL the first DOM item (difficulty) sits on the right
                val diffRect = RectF(firstLeft, cyTop, firstLeft + wd1, cyTop + 20f)
                val typeRect = if (rtl) RectF(x0, cyTop, x0 + wd2, cyTop + 20f) else RectF(x0 + wd1 + 5f, cyTop, x0 + wd1 + 5f + wd2, cyTop + 20f)
                NeonUi.round(c, diffRect, 7f, a(diffCol, .13f), diffCol, 1.5f, p)
                NeonUi.label(c, dName, diffRect.centerX(), diffRect.centerY() + 3.5f, 10f, diffCol, NeonUi.black, Paint.Align.CENTER, 0f, p)
                if (dbl) { NeonUi.round(c, typeRect, 7f, 0x22C020FF, Color.rgb(255, 0, 255), 1f, p); NeonUi.label(c, typeLbl, typeRect.centerX(), typeRect.centerY() + 3.5f, 10f, Color.rgb(255, 0, 255), NeonUi.black, Paint.Align.CENTER, 0f, p) }
                else { NeonUi.round(c, typeRect, 7f, 0x0FFFFFFF, 0x21FFFFFF, 1f, p); NeonUi.label(c, typeLbl, typeRect.centerX(), typeRect.centerY() + 3.5f, 10f, soft, NeonUi.black, Paint.Align.CENTER, 0f, p) }
                yy += 52f + 10f
                // title + description (text-align: right in the original)
                val tx = innerR
                p.reset(); p.isAntiAlias = true; p.typeface = NeonUi.black; p.textSize = 17f; p.textAlign = Paint.Align.RIGHT; p.color = cardCol
                p.setShadowLayer(10f, 0f, 0f, a(cardCol, .6f))
                c.drawText(if (dbl) ChallengeStrings.t(language, "dct_double") else DailyText.typeName(it.type, language), tx, yy + 17f, p); p.clearShadowLayer()
                yy += 22f + 10f
                for (ln in descLines) { NeonUi.label(c, ln, tx, yy + 13f, 12f, soft, NeonUi.bold, Paint.Align.RIGHT, 0f, p); yy += 18f }
                // goals
                for (g in it.goals) {
                    yy += 10f + 6f
                    val gr = RectF(r.left + 2f + pad, yy, r.right - 2f - pad, yy + 43f)
                    NeonUi.round(c, gr, 10f, Color.rgb(10, 18, 48), a(cardCol, .33f), 1.5f, p)
                    val ic = if (rtl) gr.right - 14f - 9f else gr.left + 14f + 9f
                    EmojiIcons.draw(c, "🎯", ic, gr.centerY(), 18f, p)
                    val gi = ic + dir * 26f
                    EmojiIcons.draw(c, goalIcon[g.first] ?: "🎯", gi, gr.centerY(), 15f, p)
                    val gt = if (g.first == "shards") "${g.second} " + d("shards") else "${g.second} " + ChallengeStrings.t(language, mapOf("time" to "dc_seconds", "kills" to "dc_kills", "bosses" to "dc_bosses", "rounds" to "dc_rounds", "no_damage_rounds" to "dc_rounds_no_damage")[g.first] ?: "dc_kills")
                    NeonUi.label(c, gt, if (rtl) gi - 16f else gi + 16f, gr.centerY() + 4.5f, 13f, Color.WHITE, NeonUi.black, if (rtl) Paint.Align.RIGHT else Paint.Align.LEFT, 0f, p)
                    yy += 43f
                }
                // modifier
                if (modTxt.isNotEmpty()) {
                    yy += 10f + 6f
                    val mc = hex(modColor[modTxt] ?: 0x52f7ff)
                    val mr = RectF(r.left + 2f + pad, yy, r.right - 2f - pad, yy + 48f)
                    NeonUi.round(c, mr, 10f, a(mc, .08f), mc, 1.5f, p)
                    val mi = if (rtl) mr.right - 12f - 9f else mr.left + 12f + 9f
                    EmojiIcons.draw(c, modIcon[modTxt] ?: "✨", mi, mr.centerY(), 18f, p)
                    val mt = if (rtl) mi - 18f else mi + 18f
                    val al = if (rtl) Paint.Align.RIGHT else Paint.Align.LEFT
                    NeonUi.label(c, ChallengeStrings.t(language, "mod_$modTxt"), mt, mr.top + 21f, 11f, mc, NeonUi.black, al, .05f, p)
                    NeonUi.label(c, d("mod_${modTxt}_desc"), mt, mr.top + 36f, 10f, soft, NeonUi.bold, al, 0f, p)
                }
                // badges
                if (dbl) {
                    val bw = textW("DOUBLE", 9f, NeonUi.black, .1f) + 28f
                    val bd = RectF(r.right - 12f - bw, r.top + 12f, r.right - 12f, r.top + 12f + 22f)
                    glowRect(c, bd, 6f, 0x88FF00FF.toInt(), 10f)
                    fillGrad(c, bd, 6f, bd.left, bd.top, bd.right, bd.bottom, Color.rgb(255, 0, 255), Color.rgb(155, 108, 255))
                    NeonUi.label(c, "DOUBLE", bd.centerX() - 7f, bd.centerY() + 3.2f, 9f, Color.WHITE, NeonUi.black, Paint.Align.CENTER, .1f, p)
                    EmojiIcons.draw(c, "✨", bd.right - 11f, bd.centerY(), 10f, p)
                }
                if (done) {
                    val txt = "✓ " + d("dc_completed"); val bw = textW(txt, 11f, NeonUi.black) + 20f
                    val bd = RectF(r.left + 12f, r.top + 12f, r.left + 12f + bw, r.top + 12f + 26f)
                    p.reset(); p.isAntiAlias = true; p.color = green; c.drawRoundRect(bd, 8f, 8f, p)
                    NeonUi.label(c, txt, bd.centerX(), bd.centerY() + 4f, 11f, Color.rgb(5, 8, 20), NeonUi.black, Paint.Align.CENTER, 0f, p)
                } else if (selected) {
                    val cc = RectF(r.left + 10f, r.top + 10f, r.left + 42f, r.top + 42f)
                    p.reset(); p.isAntiAlias = true; p.color = green; c.drawCircle(cc.centerX(), cc.centerY(), 16f, p)
                    NeonUi.label(c, "✓", cc.centerX(), cc.centerY() + 7f, 20f, Color.rgb(5, 8, 20), NeonUi.black, Paint.Align.CENTER, 0f, p)
                }
            }
            if (!done) cardHits.add(RectF(r) to it)
            y += hgt + 10f
        }
        val contentH = y + scroll - body.top + 8f
        maxScroll = maxOf(0f, contentH - body.height())
        scroll = scroll.coerceIn(0f, maxScroll)
        c.restore()
        // top coloured edge of the body
        p.reset(); p.isAntiAlias = true; p.shader = LinearGradient(body.left, 0f, body.right, 0f, intArrayOf(Color.TRANSPARENT, gold, Color.TRANSPARENT), null, Shader.TileMode.CLAMP)
        p.alpha = 190; c.drawRect(body.left + 8f, body.top, body.right - 8f, body.top + 2f, p); p.shader = null
        stroke(c, RectF(body), 20f, NeonUi.border, 1.5f)
        // ---- floating start bar (#dcStartBar, mobile column layout) ----
        startHit.setEmpty()
        if (sel != null) {
            val bw = minOf(560f, 360f - 28f); val bx = (360f - bw) / 2f
            val sb = RectF(bx, lh - 16f - barH, bx + bw, lh - 16f)
            fillGrad(c, sb, 18f, sb.left, sb.top, sb.right, sb.bottom, 0xFF0A2416.toInt(), 0xFF05080F.toInt())
            glowRect(c, sb, 18f, 0x444DFFB8, 24f)
            stroke(c, sb, 18f, green, 1.5f)
            val ibx = if (rtl) sb.right - 14f - 38f else sb.left + 14f
            val ib = RectF(ibx, sb.top + 12f, ibx + 38f, sb.top + 12f + 38f)
            NeonUi.round(c, ib, 11f, 0x184DFFB8, 0x554DFFB8, 1.5f, p)
            EmojiIcons.draw(c, if (sel.isDouble) "✨" else DailyText.icon(sel.type), ib.centerX(), ib.centerY(), 20f, p)
            val nm = if (sel.isDouble) ChallengeStrings.t(language, "dct_double") else DailyText.typeName(sel.type, language)
            NeonUi.label(c, nm, if (rtl) ib.left - 10f else ib.right + 10f, ib.centerY() + 5f, 13f, green, NeonUi.black, if (rtl) Paint.Align.RIGHT else Paint.Align.LEFT, 0f, p)
            startHit.set(sb.left + 12f, ib.bottom + 10f, sb.right - 12f, ib.bottom + 10f + 50f)
            glowRect(c, startHit, 12f, 0x554DFFB8, 14f)
            fillGrad(c, startHit, 12f, startHit.left, startHit.top, startHit.right, startHit.bottom, green, Color.rgb(0, 200, 138))
            stroke(c, startHit, 12f, green, 1.5f)
            NeonUi.label(c, "▶ " + DcBarStrings.t(language, "dc_play_now"), startHit.centerX(), startHit.centerY() + 5f, 14f, Color.rgb(5, 8, 15), NeonUi.black, Paint.Align.CENTER, 0f, p)
        }
        c.restore()
        postInvalidateDelayed(1000)
    }

    override fun onTouchEvent(e: MotionEvent): Boolean {
        kin.onTouch(e, moved)
        when (e.actionMasked) {
            MotionEvent.ACTION_DOWN -> { downY = e.y; moved = false; start = scroll }
            MotionEvent.ACTION_MOVE -> {
                if (kotlin.math.abs(e.y - downY) > 12f) moved = true
                if (moved) { scroll = (start - (e.y - downY) / scale).coerceIn(0f, maxScroll); invalidate() }
            }
            MotionEvent.ACTION_UP -> if (!moved) {
                val x = e.x / scale; val y = e.y / scale
                if (closeHit.contains(x, y)) UiSound.closeThen(onClose)
                else if (!startHit.isEmpty && startHit.contains(x, y)) { items.firstOrNull { it.id == sel }?.let { UiSound.click(); onPlay(it) } }
                else if (bodyHit.contains(x, y)) {
                    for ((r, it) in cardHits) if (r.contains(x, y)) { UiSound.click(); sel = if (sel == it.id) "" else it.id; invalidate(); break }
                }
            }
        }
        return true
    }
}
