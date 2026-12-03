package com.oussama.neonrift

import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.RectF
import android.view.MotionEvent
import android.view.View
import java.util.Calendar

/** Daily challenge state: today's seed (yyyymmdd) selects the core's mutator (seed % 5); best wave per day is kept. */
object ChallengeStore {
    private fun p(c: Context) = c.getSharedPreferences("neon_challenge", Context.MODE_PRIVATE)
    fun seed(): Int { val c = Calendar.getInstance(); return c.get(Calendar.YEAR) * 10000 + (c.get(Calendar.MONTH) + 1) * 100 + c.get(Calendar.DAY_OF_MONTH) }
    fun best(c: Context, seed: Int = seed()) = p(c).getInt("best_$seed", 0)
    fun streak(c: Context) = p(c).getInt("days", 0)
    /** Records a finished run; returns bonus shards (once per day, on the first run that reaches wave 3). */
    fun record(c: Context, wave: Int): Int {
        val sd = seed()
        if (wave > best(c, sd)) p(c).edit().putInt("best_$sd", wave).apply()
        if (wave >= 3 && !p(c).getBoolean("paid_$sd", false)) {
            p(c).edit().putBoolean("paid_$sd", true).putInt("days", streak(c) + 1).apply()
            val bonus = 25 + wave * 3
            MetaStore.addShards(c, bonus); return bonus
        }
        return 0
    }
    fun paid(c: Context) = p(c).getBoolean("paid_${seed()}", false)
}

/** Daily challenge screen: today's mutator, best wave and a play button. */
class NativeChallengeView(context: Context, private val language: String, private val onPlay: (Int) -> Unit, private val onClose: () -> Unit) : View(context) {
    private val p = Paint()
    private val rtl get() = language == "ar"
    private var scale = 1f
    private val closeHit = RectF(); private val playHit = RectF()
    private fun mx(l: Float, w: Float) = if (rtl) 360f - l - w else l
    private val ar get() = language == "ar"

    private val names = listOf(
        "Glass Cannon" to "المدفع الزجاجي", "Swarm" to "السرب", "Armored" to "مدرّع", "Fast" to "سريع", "Frail + Regen" to "هش مع تجدد")
    private val descs = listOf(
        "You deal more damage but have far less health." to "ضرر أعلى بكثير لكن صحتك أقل بكثير.",
        "Far more enemies, but each one is weaker." to "أعداء أكثر بكثير لكن كل واحد أضعف.",
        "Enemies have extra armor and health." to "الأعداء أكثر صحة ودروعاً.",
        "Enemies move and shoot faster." to "الأعداء أسرع حركة وإطلاقاً.",
        "Low maximum health but constant regeneration." to "صحة قصوى منخفضة مع تجدد مستمر.")
    private val icons = listOf("🔫", "🐝", "🛡", "⚡", "💚")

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

        val seed = ChallengeStore.seed(); val m = seed % 5
        val card = RectF(24f, 100f, 336f, 330f)
        NeonUi.round(c, card, 22f, Color.rgb(10, 20, 36), NeonUi.pink and 0x00FFFFFF or 0xAA000000.toInt(), 1.6f, p, NeonUi.pink and 0x00FFFFFF or 0x33000000)
        NeonUi.label(c, "%04d-%02d-%02d".format(seed / 10000, seed / 100 % 100, seed % 100), 180f, 124f, 12f, NeonUi.slate, NeonUi.mono, Paint.Align.CENTER, .1f, p)
        NeonUi.label(c, icons[m], 180f, 176f, 44f, Color.WHITE, NeonUi.bold, Paint.Align.CENTER, 0f, p)
        NeonUi.label(c, if (ar) names[m].second else names[m].first, 180f, 212f, 20f, NeonUi.pink, NeonUi.black, Paint.Align.CENTER, .04f, p)
        var y = 238f
        for (ln in wrap(if (ar) descs[m].second else descs[m].first, 260f, 12.5f)) { NeonUi.label(c, ln, 180f, y, 12.5f, NeonUi.slate, NeonUi.bold, Paint.Align.CENTER, 0f, p); y += 17f }
        val best = ChallengeStore.best(context)
        NeonUi.label(c, (if (ar) "أفضل موجة اليوم: " else "Best wave today: ") + best, 180f, 304f, 13.5f, NeonUi.gold, NeonUi.black, Paint.Align.CENTER, 0f, p)

        playHit.set(40f, 352f, 320f, 404f)
        NeonUi.round(c, playHit, 18f, Color.rgb(255, 176, 70), Color.rgb(255, 200, 100), 1.4f, p, 0x66FF9F43.toInt())
        NeonUi.label(c, if (ar) "ابدأ التحدي" else "START CHALLENGE", playHit.centerX(), playHit.centerY() + 7f, 19f, Color.rgb(40, 20, 0), NeonUi.black, Paint.Align.CENTER, .04f, p)
        val note = if (ChallengeStore.paid(context)) (if (ar) "✓ تم استلام مكافأة اليوم" else "✓ Today's reward claimed") else (if (ar) "بلوغ الموجة 3 يمنحك شظايا إضافية" else "Reach wave 3 for bonus shards")
        NeonUi.label(c, note, 180f, 430f, 12f, if (ChallengeStore.paid(context)) Color.rgb(77, 255, 184) else NeonUi.slate, NeonUi.bold, Paint.Align.CENTER, 0f, p)
        NeonUi.label(c, (if (ar) "أيام مكتملة: " else "Days completed: ") + ChallengeStore.streak(context), 180f, 452f, 12f, NeonUi.cyan, NeonUi.bold, Paint.Align.CENTER, 0f, p)
        c.restore()
    }

    override fun onTouchEvent(e: MotionEvent): Boolean {
        if (e.actionMasked == MotionEvent.ACTION_UP) {
            val x = e.x / scale; val y = e.y / scale
            if (closeHit.contains(x, y)) onClose() else if (playHit.contains(x, y)) onPlay(ChallengeStore.seed())
        }
        return true
    }
}
