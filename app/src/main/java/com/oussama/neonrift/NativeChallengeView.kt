package com.oussama.neonrift

import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.RectF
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

/** Daily challenge screen: today's three generated challenges (tap one to play). */
class NativeChallengeView(context: Context, private val language: String, private val onPlay: (DailyItem) -> Unit, private val onClose: () -> Unit) : View(context) {
    private val p = Paint()
    private val rtl get() = language == "ar"
    private var scale = 1f
    private val closeHit = RectF()
    private val cardHits = Array(3) { RectF() }
    private var sel = ""  // dailyChallengeUI _dcSelectedId: tapping a card selects it, the bottom bar starts it
    private val startHit = RectF()
    private val items = DailyChallenges.list(context)
    private fun mx(l: Float, w: Float) = if (rtl) 360f - l - w else l
    private val ar get() = language == "ar"

    private fun wrap(t: String, maxW: Float, size: Float): List<String> {
        p.reset(); p.textSize = size; p.typeface = NeonUi.bold
        val out = ArrayList<String>(); var line = ""
        for (w in t.split(" ")) {
            val cand = if (line.isEmpty()) w else "$line $w"
            if (p.measureText(cand) > maxW && line.isNotEmpty()) { out.add(line); line = w } else line = cand
        }
        if (line.isNotEmpty()) out.add(line); return out
    }

    override fun onDraw(c: Canvas) {
        val w = width.toFloat(); val h = height.toFloat()
        scale = w / 360f; val lh = h / scale
        c.save(); c.scale(scale, scale)
        NeonUi.backdrop(c, 360f, lh, System.nanoTime() / 1e9f, p)
        closeHit.set(mx(20f, 40f), 24f, mx(20f, 40f) + 40f, 64f)
        NeonUi.round(c, closeHit, 20f, Color.rgb(12, 20, 40), NeonUi.border, 1.2f, p)
        p.reset(); p.isAntiAlias = true; p.style = Paint.Style.STROKE; p.strokeWidth = 2.2f; p.strokeCap = Paint.Cap.ROUND; p.color = NeonUi.text
        c.drawLine(closeHit.centerX() - 6f, closeHit.centerY() - 6f, closeHit.centerX() + 6f, closeHit.centerY() + 6f, p)
        c.drawLine(closeHit.centerX() + 6f, closeHit.centerY() - 6f, closeHit.centerX() - 6f, closeHit.centerY() + 6f, p)
        NeonUi.gradientTitle(c, ChallengeStrings.t(language, "dc_title").uppercase(), 180f, 52f, 22f, .06f, p)
        NeonUi.label(c, DcBarStrings.t(language, "dc_sub"), 180f, 82f, 11.5f, NeonUi.slate, NeonUi.bold, Paint.Align.CENTER, 0f, p)
        run {  // dc-streak-bar: Streak | Best | Time left (to local midnight)
            val cal = java.util.Calendar.getInstance(); val now = cal.timeInMillis
            cal.set(java.util.Calendar.HOUR_OF_DAY, 0); cal.set(java.util.Calendar.MINUTE, 0); cal.set(java.util.Calendar.SECOND, 0); cal.set(java.util.Calendar.MILLISECOND, 0); cal.add(java.util.Calendar.DAY_OF_YEAR, 1)
            val left = ((cal.timeInMillis - now) / 1000).coerceAtLeast(0)
            val tl = "%02d:%02d:%02d".format(left / 3600, left / 60 % 60, left % 60)
            val bar = RectF(16f, 96f, 344f, 136f)
            NeonUi.round(c, bar, 14f, Color.rgb(10, 20, 36), Color.rgb(30, 50, 70), 1.2f, p)
            val labs = arrayOf("dc_streak", "dc_best_streak", "dc_time_left")
            val vals = arrayOf(DailyChallenges.streak(context).toString(), DailyChallenges.bestStreak(context).toString(), tl)
            for (k in 0 until 3) {
                val cx = bar.left + (bar.width() / 3f) * (k + .5f)
                NeonUi.label(c, DcBarStrings.t(language, labs[k]), cx, bar.top + 15f, 9.5f, NeonUi.slate, NeonUi.bold, Paint.Align.CENTER, 0f, p)
                NeonUi.label(c, vals[k], cx, bar.top + 32f, 14f, if (k == 2) NeonUi.cyan else NeonUi.gold, NeonUi.black, Paint.Align.CENTER, 0f, p)
            }
            postInvalidateDelayed(1000)
        }
        for (i in 0 until 3) {
            val it = items.getOrNull(i) ?: continue
            val top = 148f + i * 118f
            val r = cardHits[i]; r.set(16f, top, 344f, top + 108f)
            val done = DailyChallenges.done(context, it.id)
            val col = DailyText.diffColor(it.difficulty)
            val on = sel == it.id
            NeonUi.round(c, r, 18f, if (on) Color.rgb(14, 30, 52) else Color.rgb(10, 20, 36), if (done) Color.rgb(77, 255, 184) else if (it.isDouble) Color.rgb(255, 0, 255) else col, if (on) 2.6f else 1.6f, p, if (on) (col and 0x00FFFFFF) or 0x66000000 else 0)
            EmojiIcons.draw(c, if (it.isDouble) "✨" else DailyText.icon(it.type), 44f, top + 34f, 30f, p)
            NeonUi.label(c, DailyText.diffName(it.difficulty, language), 44f, top + 66f, 10f, col, NeonUi.black, Paint.Align.CENTER, .06f, p)
            var y = top + 24f
            for (ln in wrap(DailyText.title(it, language), 230f, 14f).take(2)) { NeonUi.label(c, ln, 74f, y, 14f, NeonUi.text, NeonUi.black, Paint.Align.LEFT, 0f, p); y += 17f }
            for (g in it.goals) { NeonUi.label(c, "• " + DailyText.goal(g, language), 74f, y, 11.5f, NeonUi.slate, NeonUi.bold, Paint.Align.LEFT, 0f, p); y += 15f }
            val m = DailyText.modifier(it.modifier, language)
            if (m.isNotEmpty()) NeonUi.label(c, m, 74f, top + 100f, 10.5f, NeonUi.cyan, NeonUi.bold, Paint.Align.LEFT, 0f, p)
            if (it.isDouble) {  // dailyChallengeUI.js doubleBadge: magenta "✨ DOUBLE" tag
                val bd = RectF(r.right - 74f, r.bottom - 22f, r.right - 10f, r.bottom - 6f)
                NeonUi.round(c, bd, 6f, Color.rgb(150, 20, 190), Color.rgb(255, 0, 255), 1f, p, Color.argb(120, 255, 0, 255))
                NeonUi.label(c, "✨ DOUBLE", bd.centerX(), bd.centerY() + 3.5f, 9f, Color.WHITE, NeonUi.black, Paint.Align.CENTER, .05f, p)
            }
            NeonUi.label(c, if (done) "✓" else "💎 ${it.reward}", 332f, top + 24f, 13f, if (done) Color.rgb(77, 255, 184) else NeonUi.gold, NeonUi.black, Paint.Align.RIGHT, 0f, p)
        }
        items.firstOrNull { it.id == sel }?.let { it ->  // dcStartBar: icon + name + "▶ Play now"
            val bar = RectF(12f, lh - 72f, 348f, lh - 14f)
            NeonUi.round(c, bar, 18f, Color.argb(240, 8, 16, 32), NeonUi.cyan, 1.4f, p, Color.argb(70, 82, 247, 255))
            EmojiIcons.draw(c, if (it.isDouble) "✨" else DailyText.icon(it.type), mx(30f, 0f), bar.centerY(), 22f, p)
            val al = if (rtl) Paint.Align.RIGHT else Paint.Align.LEFT
            NeonUi.label(c, DailyText.title(it, language), if (rtl) 330f - 22f else 30f + 22f, bar.centerY() + 5f, 13f, NeonUi.text, NeonUi.black, al, 0f, p)
            val bw = 118f; val bx = if (rtl) bar.left + 8f else bar.right - 8f - bw
            startHit.set(bx, bar.top + 8f, bx + bw, bar.bottom - 8f)
            p.reset(); p.isAntiAlias = true; p.shader = android.graphics.LinearGradient(startHit.left, 0f, startHit.right, 0f, NeonUi.cyan, NeonUi.purple, android.graphics.Shader.TileMode.CLAMP)
            c.drawRoundRect(startHit, 14f, 14f, p); p.shader = null
            NeonUi.label(c, "▶ " + DcBarStrings.t(language, "dc_play_now"), startHit.centerX(), startHit.centerY() + 5f, 12.5f, Color.rgb(4, 8, 20), NeonUi.black, Paint.Align.CENTER, 0f, p)
        } ?: startHit.setEmpty()
        c.restore()
    }

    override fun onTouchEvent(e: MotionEvent): Boolean {
        if (e.actionMasked == MotionEvent.ACTION_UP) {
            val x = e.x / scale; val y = e.y / scale
            if (closeHit.contains(x, y)) UiSound.closeThen(onClose)
            else if (!startHit.isEmpty && startHit.contains(x, y)) { items.firstOrNull { it.id == sel }?.let { UiSound.click(); onPlay(it) } }
            else for (i in 0 until 3) {
                val it = items.getOrNull(i) ?: continue
                if (cardHits[i].contains(x, y) && !DailyChallenges.done(context, it.id)) { UiSound.click(); sel = if (sel == it.id) "" else it.id; invalidate() }
            }
        }
        return true
    }
}
