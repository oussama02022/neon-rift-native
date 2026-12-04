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
    private val types = mapOf(
        "survival" to ("Survival" to "البقاء"), "kills" to ("Kills" to "القتل"), "boss_rush" to ("Boss Rush" to "سباق الزعماء"),
        "rounds" to ("Rounds" to "الجولات"), "no_damage" to ("No Damage" to "بلا ضرر"), "shards" to ("Shards" to "الشظايا"))
    private val icons = mapOf("survival" to "⏱️", "kills" to "⚔️", "boss_rush" to "👑", "rounds" to "🌊", "no_damage" to "🛡️", "shards" to "💎")
    private val mods = mapOf(
        "xp_boost" to ("📚 XP boost" to "📚 مضاعف الخبرة"), "shard_boost" to ("💎 Shard boost" to "💎 مضاعف الشظايا"),
        "fast_enemies" to ("💨 Fast enemies" to "💨 أعداء سريعون"), "tank_enemies" to ("🛡️ Tough enemies" to "🛡️ أعداء أقوياء"),
        "rush" to ("⚡ Rush" to "⚡ هجوم متواصل"), "glass_cannon" to ("🔴 Glass cannon" to "🔴 مدفع زجاجي"),
        "bonus_shards" to ("🎁 Bonus shards" to "🎁 شظايا إضافية"), "one_life" to ("💀 One life" to "💀 حياة واحدة"))
    private val goals = mapOf(
        "time" to ("Survive %d s" to "نجُ لمدة %d ث"), "kills" to ("Kill %d enemies" to "اقتل %d عدواً"), "bosses" to ("Defeat %d bosses" to "اهزم %d زعماء"),
        "rounds" to ("Clear %d rounds" to "أكمل %d جولات"), "no_damage_rounds" to ("%d rounds without damage" to "%d جولات بلا ضرر"), "shards" to ("Earn %d shards" to "اجمع %d شظية"))
    fun icon(t: String) = icons[t] ?: "🎯"
    fun typeName(t: String, ar: Boolean) = types[t]?.let { if (ar) it.second else it.first } ?: t
    fun title(i: DailyItem, ar: Boolean) = if (i.isDouble) (if (ar) "تحدٍّ مزدوج: " else "Double: ") + typeName(i.type, ar) + " + " + typeName(i.secondary, ar) else typeName(i.type, ar)
    fun modifier(m: String, ar: Boolean) = mods[m]?.let { if (ar) it.second else it.first } ?: ""
    fun goal(g: Pair<String, Int>, ar: Boolean) = goals[g.first]?.let { (if (ar) it.second else it.first).format(g.second) } ?: "${g.first} ${g.second}"
    fun diffName(d: String, ar: Boolean) = when (d) { "easy" -> if (ar) "سهل" else "EASY"; "medium" -> if (ar) "متوسط" else "MEDIUM"; else -> if (ar) "صعب" else "HARD" }
    fun diffColor(d: String) = when (d) { "easy" -> Color.rgb(77, 255, 184); "medium" -> Color.rgb(255, 209, 102); else -> Color.rgb(255, 77, 109) }
}

/** Daily challenge screen: today's three generated challenges (tap one to play). */
class NativeChallengeView(context: Context, private val language: String, private val onPlay: (DailyItem) -> Unit, private val onClose: () -> Unit) : View(context) {
    private val p = Paint()
    private val rtl get() = language == "ar"
    private var scale = 1f
    private val closeHit = RectF()
    private val cardHits = Array(3) { RectF() }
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
        NeonUi.gradientTitle(c, if (ar) "التحدي اليومي" else "DAILY CHALLENGE", 180f, 52f, 22f, .06f, p)
        val d = DailyChallenges.today()
        NeonUi.label(c, "%04d-%02d-%02d  •  %d/3".format(d / 10000, d / 100 % 100, d % 100, DailyChallenges.doneCount(context)), 180f, 86f, 12f, NeonUi.slate, NeonUi.mono, Paint.Align.CENTER, .1f, p)
        for (i in 0 until 3) {
            val it = items.getOrNull(i) ?: continue
            val top = 104f + i * 118f
            val r = cardHits[i]; r.set(16f, top, 344f, top + 108f)
            val done = DailyChallenges.done(context, it.id)
            val col = DailyText.diffColor(it.difficulty)
            NeonUi.round(c, r, 18f, Color.rgb(10, 20, 36), if (done) Color.rgb(77, 255, 184) else col, 1.6f, p)
            EmojiIcons.draw(c, if (it.isDouble) "✨" else DailyText.icon(it.type), 44f, top + 34f, 30f, p)
            NeonUi.label(c, DailyText.diffName(it.difficulty, ar), 44f, top + 66f, 10f, col, NeonUi.black, Paint.Align.CENTER, .06f, p)
            var y = top + 24f
            for (ln in wrap(DailyText.title(it, ar), 230f, 14f).take(2)) { NeonUi.label(c, ln, 74f, y, 14f, NeonUi.text, NeonUi.black, Paint.Align.LEFT, 0f, p); y += 17f }
            for (g in it.goals) { NeonUi.label(c, "• " + DailyText.goal(g, ar), 74f, y, 11.5f, NeonUi.slate, NeonUi.bold, Paint.Align.LEFT, 0f, p); y += 15f }
            val m = DailyText.modifier(it.modifier, ar)
            if (m.isNotEmpty()) NeonUi.label(c, m, 74f, top + 100f, 10.5f, NeonUi.cyan, NeonUi.bold, Paint.Align.LEFT, 0f, p)
            NeonUi.label(c, if (done) "✓" else "💎 ${it.reward}", 332f, top + 24f, 13f, if (done) Color.rgb(77, 255, 184) else NeonUi.gold, NeonUi.black, Paint.Align.RIGHT, 0f, p)
        }
        NeonUi.label(c, (if (ar) "إكمال الثلاثة: +30 💎" else "Complete all 3: +30 💎") + "   " + (if (ar) "السلسلة: " else "Streak: ") + DailyChallenges.streak(context), 180f, 470f, 12f, NeonUi.cyan, NeonUi.bold, Paint.Align.CENTER, 0f, p)
        c.restore()
    }

    override fun onTouchEvent(e: MotionEvent): Boolean {
        if (e.actionMasked == MotionEvent.ACTION_UP) {
            val x = e.x / scale; val y = e.y / scale
            if (closeHit.contains(x, y)) onClose()
            else for (i in 0 until 3) {
                val it = items.getOrNull(i) ?: continue
                if (cardHits[i].contains(x, y) && !DailyChallenges.done(context, it.id)) onPlay(it)
            }
        }
        return true
    }
}
