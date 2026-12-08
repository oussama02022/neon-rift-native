package com.oussama.neonrift

import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.RectF
import android.view.MotionEvent
import android.view.View
import kotlin.math.abs
import kotlin.math.roundToInt

/** Daily rewards: 28-day cycle, 24h cooldown, streak bonus +3%/day (max 30%) as in js/ui/daily.js. Shown amounts are half of the listed shards, as in the original. */
object DailyStore {
    private fun p(c: Context) = c.getSharedPreferences("neon_daily", Context.MODE_PRIVATE)
    private val base = intArrayOf(20, 35, 55, 80, 120, 180, 300)
    private val mult = doubleArrayOf(1.0, 1.5, 2.0, 2.5)
    private val colors = arrayOf(
        intArrayOf(0x52f7ff, 0x52f7ff, 0x4dffb8, 0x4dffb8, 0x9b6cff, 0x9b6cff, 0xffd166),
        intArrayOf(0x52f7ff, 0x4dffb8, 0x4dffb8, 0x9b6cff, 0x9b6cff, 0xc77dff, 0xffd166),
        intArrayOf(0x4dffb8, 0x4dffb8, 0x9b6cff, 0x9b6cff, 0xc77dff, 0xc77dff, 0xffd166),
        intArrayOf(0x9b6cff, 0x9b6cff, 0xc77dff, 0xc77dff, 0xff7ac8, 0xff7ac8, 0xffd166))

    fun reward(day: Int): Int {
        val w = (day - 1) / 7; val d = (day - 1) % 7
        var s = if (w == 0) base[d] else ((base[d] * mult[w] / 2).roundToInt() * 2)
        if (day == 28) s = 1100
        return s / 2
    }
    fun color(day: Int) = 0xFF000000.toInt() or colors[(day - 1) / 7][(day - 1) % 7]
    fun currentDay(c: Context) = p(c).getInt("day", 1)
    fun streak(c: Context) = p(c).getInt("streak", 0)
    private fun last(c: Context) = p(c).getLong("last", 0L)
    fun msLeft(c: Context): Long = if (last(c) == 0L) 0L else (last(c) + 24L * 3600_000L - SecurityGuard.trustedNow(c)).coerceAtLeast(0L)
    fun available(c: Context) = msLeft(c) == 0L
    fun nextStreak(c: Context): Int { val l = last(c); return if (l == 0L || SecurityGuard.trustedNow(c) - l >= 48L * 3600_000L) 1 else streak(c) + 1 }
    fun bonusPct(streak: Int) = minOf(0.30, maxOf(0, streak - 1) * 0.03)

    // ---- ad-related parts of daily.js: ×2 with an ad after a claim, missed days (pending) recovered with 3 ads (DAILY_CONFIG.recoverAds)
    const val RECOVER_ADS = 3
    private const val MAX_PENDING = 7
    class Pending(val day: Int, val shards: Int, val isBig: Boolean)
    fun bonus(c: Context) = p(c).getInt("bonus", 0)
    fun takeBonus(c: Context): Int { val b = bonus(c); if (b <= 0) return 0; p(c).edit().putInt("bonus", 0).apply(); MetaStore.addShards(c, b); return b }
    fun pending(c: Context): List<Pending> {
        val a = try { org.json.JSONArray(p(c).getString("pending", "[]")) } catch (e: Exception) { org.json.JSONArray() }
        return (0 until a.length()).map { val o = a.getJSONObject(it); Pending(o.getInt("day"), o.getInt("shards"), o.optBoolean("big")) }
    }
    private fun savePending(c: Context, l: List<Pending>) {
        val a = org.json.JSONArray(); l.forEach { a.put(org.json.JSONObject().put("day", it.day).put("shards", it.shards).put("big", it.isBig)) }
        p(c).edit().putString("pending", a.toString()).apply()
    }
    /** dailyProcessTime: days skipped since the last claim become pending (max 7). Days already recovered since the last claim are not re-added
     *  (the original re-adds them on every open, which would let a recovered day be recovered again). */
    fun processTime(c: Context) {
        val l = last(c); if (l == 0L) return
        val hours = (SecurityGuard.trustedNow(c) - l) / 3600_000.0
        if (hours < 24) return
        val passed = Math.floor(hours / 24).toInt(); if (passed <= 1) return
        val list = pending(c).toMutableList(); val rec = p(c).getString("recovered", "") ?: ""
        for (i in 0 until passed - 1) {
            val md = ((currentDay(c) + i) % 28) + 1
            if (list.any { it.day == md } || (",$rec,").contains(",$md,")) continue
            list.add(Pending(md, reward(md), md % 7 == 0))
        }
        savePending(c, if (list.size > MAX_PENDING) list.takeLast(MAX_PENDING) else list)
    }
    /** Recovery in progress (adsWatched survives leaving the app, like state.daily.recovering): day, ads watched. */
    fun recoveringDay(c: Context) = p(c).getInt("recDay", 0)
    fun recoveringAds(c: Context) = p(c).getInt("recAds", 0)
    fun startRecover(c: Context, day: Int) { p(c).edit().putInt("recDay", day).putInt("recAds", 0).apply() }
    fun adWatched(c: Context) { p(c).edit().putInt("recAds", recoveringAds(c) + 1).apply() }
    fun cancelRecover(c: Context) { p(c).edit().putInt("recDay", 0).putInt("recAds", 0).apply() }
    fun completeRecover(c: Context): Int {
        val day = recoveringDay(c); val list = pending(c).toMutableList(); val pd = list.firstOrNull { it.day == day } ?: run { cancelRecover(c); return 0 }
        list.remove(pd); savePending(c, list)
        val rec = (p(c).getString("recovered", "") ?: "") + (if ((p(c).getString("recovered", "") ?: "").isEmpty()) "" else ",") + day
        p(c).edit().putString("recovered", rec).apply()
        MetaStore.addShards(c, pd.shards); cancelRecover(c); return pd.shards
    }

    /** Returns shards granted, or 0 when not available. */
    fun claim(c: Context): Int {
        if (!available(c)) return 0
        val day = currentDay(c); val st = nextStreak(c)
        val give = Math.round(reward(day) * (1 + bonusPct(st))).toInt()
        MetaStore.addShards(c, give)
        p(c).edit().putLong("last", SecurityGuard.trustedNow(c)).putInt("bonus", give).putString("recovered", "").putInt("streak", st).putInt("day", if (day >= 28) 1 else day + 1).apply()
        return give
    }
}

class NativeDailyView(context: Context, private val language: String, private val onClose: () -> Unit) : View(context) {
    private val p = Paint()
    private val rtl get() = language == "ar"
    private var scale = 1f
    private var scroll = 0f; private var maxScroll = 0f
    private val kin = KineticScroll(this, { scroll }, { scroll = it }, { maxScroll }, { scale })
    private var toast = ""; private var toastUntil = 0L
    private val closeHit = RectF(); private val claimHit = RectF()
    private val dblHit = RectF(); private val cancelHit = RectF(); private val recoverHits = ArrayList<Pair<RectF, Int>>()
    private var adBusy = false
    private fun a(k: String) = AdsStrings.t(language, k)
    private fun say(m: String) { toast = m; toastUntil = System.currentTimeMillis() + 1800; invalidate() }
    init { DailyStore.processTime(context) }  // dailyOpen -> dailyProcessTime
    private fun s(k: String) = DailyStrings.t(language, k)
    private fun x(k: String) = DailyExtraStrings.t(language, k)
    private fun mx(l: Float, w: Float) = if (rtl) 360f - l - w else l
    private fun dim(c: Int, a: Float) = Color.argb((a * 255).toInt(), Color.red(c), Color.green(c), Color.blue(c))
    private val purple = Color.rgb(167, 139, 250); private val gold = Color.rgb(255, 209, 102)

    override fun onDraw(c: Canvas) {
        val w = width.toFloat(); val h = height.toFloat()
        scale = w / 360f; val lh = h / scale
        c.save(); c.scale(scale, scale)
        NeonUi.backdrop(c, 360f, lh, System.nanoTime() / 1e9f, p)
        val ctx = context
        val cur = DailyStore.currentDay(ctx); val avail = DailyStore.available(ctx)
        // appbar
        closeHit.set(mx(10f, 44f), 12f, mx(10f, 44f) + 44f, 56f)
        NeonUi.round(c, closeHit, 22f, Color.rgb(12, 20, 40), NeonUi.border, 1.2f, p)
        p.reset(); p.isAntiAlias = true; p.style = Paint.Style.STROKE; p.strokeWidth = 2.2f; p.strokeCap = Paint.Cap.ROUND; p.color = NeonUi.text
        c.drawLine(closeHit.centerX() - 6f, closeHit.centerY() - 6f, closeHit.centerX() + 6f, closeHit.centerY() + 6f, p)
        c.drawLine(closeHit.centerX() + 6f, closeHit.centerY() - 6f, closeHit.centerX() - 6f, closeHit.centerY() + 6f, p)
        val pillX = if (rtl) 10f else 360f - 10f - 78f
        val pill = RectF(pillX, 12f, pillX + 78f, 56f)
        NeonUi.round(c, pill, 16f, Color.rgb(14, 22, 44), dim(gold, .43f), 1.2f, p)
        NeonIcons.draw(c, "shard", pill.left + 20f, pill.centerY(), 14f, gold, p)
        NeonUi.label(c, MetaStore.shards(ctx).toString(), pill.left + 34f, pill.centerY() + 5f, 14f, gold, NeonUi.mono, Paint.Align.LEFT, 0f, p)
        NeonUi.label(c, s("daily_title"), 180f, 34f, 20f, purple, NeonUi.black, Paint.Align.CENTER, .06f, p)
        p.reset(); p.isAntiAlias = true; p.color = purple; c.drawRoundRect(RectF(166f, 41f, 194f, 43f), 1f, 1f, p)
        // claim button area
        claimHit.set(10f, lh - 62f, 350f, lh - 14f)
        val card = RectF(10f, 68f, 350f, lh - 72f)
        NeonUi.round(c, card, 20f, Color.rgb(9, 15, 32), Color.rgb(30, 40, 70), 1.2f, p)
        c.save(); c.clipRect(card.left + 4f, card.top + 4f, card.right - 4f, card.bottom - 4f)
        var y = card.top + 12f - scroll
        val al = if (rtl) Paint.Align.RIGHT else Paint.Align.LEFT
        val ar = if (rtl) Paint.Align.LEFT else Paint.Align.RIGHT
        val L = card.left + 14f; val R = card.right - 14f
        // progress box
        val pb = RectF(L - 2f, y, R + 2f, y + 46f)
        NeonUi.round(c, pb, 16f, Color.rgb(18, 22, 52), dim(purple, .45f), 1.2f, p)
        NeonUi.label(c, s("daily_streak") + ":", if (rtl) pb.right - 14f else pb.left + 14f, pb.centerY() + 5f, 13f, Color.rgb(148, 163, 184), NeonUi.bold, al, 0f, p)
        NeonUi.label(c, "$cur / 28", if (rtl) pb.right - 14f - 68f else pb.left + 14f + 74f, pb.centerY() + 5f, 14f, purple, NeonUi.mono, al, 0f, p)
        val ms = DailyStore.msLeft(ctx)
        val stTxt = if (avail) (if (DailyStore.streak(ctx) == 0) "\uD83C\uDF81 " + s("daily_first_time") else "✓ " + s("daily_available")) else String.format(java.util.Locale.US, "%02d:%02d:%02d", ms / 3600000, ms / 60000 % 60, ms / 1000 % 60)
        NeonUi.label(c, stTxt, if (rtl) pb.left + 14f else pb.right - 14f, pb.centerY() + 5f, 13f, if (avail) Color.rgb(77, 255, 184) else Color.rgb(148, 163, 184), NeonUi.mono, ar, 0f, p)
        y += 56f
        // streak box
        val live = DailyStore.streak(ctx); val nextStreak = if (avail) live + 1 else live
        val pct = Math.round(DailyStore.bonusPct(maxOf(1, nextStreak)) * 100).toInt()
        val sb = RectF(L - 2f, y, R + 2f, y + 58f)
        NeonUi.round(c, sb, 14f, Color.argb(255, 26, 18, 12), Color.argb(150, 255, 159, 67), 1.2f, p)
        EmojiIcons.draw(c, "🔥", if (rtl) sb.right - 26f else sb.left + 26f, sb.centerY(), 26f, p)
        val tx = if (rtl) sb.right - 52f else sb.left + 52f
        NeonUi.label(c, x("daily_streak_days").replace("{n}", live.toString()), tx, sb.top + 24f, 14f, Color.rgb(255, 170, 100), NeonUi.black, al, 0f, p)
        NeonUi.label(c, x("daily_streak_bonus").replace("{p}", pct.toString()).replace("{m}", "30"), tx, sb.top + 42f, 10f, Color.rgb(148, 163, 184), NeonUi.bold, al, 0f, p)
        val nextBig = ((cur - 1) / 7 + 1) * 7
        val toBig = nextBig - cur
        val bigTxt = if (toBig == 0) x("daily_big_today") else x("daily_big_in").replace("{n}", toBig.toString())
        // two-line right side would clash with a long text: show it under the bonus text on narrow widths
        NeonUi.label(c, "\uD83C\uDFC6 " + bigTxt, if (rtl) sb.left + 12f else sb.right - 12f, sb.top + 24f, 10.5f, gold, NeonUi.black, ar, 0f, p)
        y += 70f
        dblHit.setEmpty()
        val bonus = DailyStore.bonus(ctx)
        if (bonus > 0) {  // daily-double-btn: «Double with an ad (+n)», once per claim
            dblHit.set(L - 2f, y, R + 2f, y + 44f)
            p.reset(); p.isAntiAlias = true
            p.shader = android.graphics.LinearGradient(dblHit.left, 0f, dblHit.right, 0f, Color.rgb(255, 209, 102), Color.rgb(255, 159, 67), android.graphics.Shader.TileMode.CLAMP)
            p.alpha = if (adBusy) 128 else 255
            c.drawRoundRect(dblHit, 12f, 12f, p); p.shader = null
            NeonUi.label(c, "\uD83D\uDCFA " + a("daily_double").replace("{n}", bonus.toString()), dblHit.centerX(), dblHit.centerY() + 5f, 14f, Color.rgb(5, 8, 20), NeonUi.black, Paint.Align.CENTER, 0f, p)
            y += 54f
        }
        // grid
        val gw = R - L; val gap = 8f; val cw = (gw - 3 * gap) / 4f; val ch = 82f
        var day = 1; var row = 0
        val gridTop = y
        while (day <= 28) {
            val wk = (day - 1) / 7; val dInWk = (day - 1) % 7
            // layout positions: week rows -> (4 cells), (2 cells + wide)
            val rowInWk = if (dInWk < 4) 0 else 1
            val col = if (dInWk < 4) dInWk else dInWk - 4
            val big = dInWk == 6
            val cy = gridTop + (wk * 2 + rowInWk) * (ch + gap)
            val cx0 = L + col * (cw + gap)
            val cxx = if (rtl) R - (cx0 - L) - (if (big) cw * 2 + gap else cw) else cx0
            val r = RectF(cxx, cy, cxx + (if (big) cw * 2 + gap else cw), cy + ch)
            if (r.bottom > card.top && r.top < card.bottom) {
                val col2 = DailyStore.color(day)
                val isCur = day == cur; val past = day < cur
                val bg = if (big) Color.rgb(36, 28, 14) else Color.rgb(10, 18, 38)
                val stroke = if (isCur) purple else if (big) dim(gold, .5f) else Color.rgb(28, 40, 66)
                NeonUi.round(c, r, 14f, bg, stroke, if (isCur || big) 1.6f else 1f, p, if (isCur) dim(purple, .3f) else 0)
                val a = if (past) .5f else 1f
                NeonUi.label(c, s("daily_day_short").uppercase() + " " + day, r.centerX(), r.top + 20f, 10.5f, dim(Color.rgb(148, 163, 184), a), NeonUi.black, Paint.Align.CENTER, 0f, p)
                NeonIcons.draw(c, if (big) "trophy" else "gem", r.centerX(), r.top + 42f, if (big) 26f else 24f, dim(if (big) gold else NeonUi.cyan, a), p)
                NeonUi.label(c, "+" + DailyStore.reward(day), r.centerX(), r.top + 70f, 13f, dim(gold, a), NeonUi.mono, Paint.Align.CENTER, 0f, p)
                if (past) NeonUi.label(c, "✓", r.right - 12f, r.top + 16f, 12f, Color.rgb(77, 255, 184), NeonUi.black, Paint.Align.CENTER, 0f, p)
                else if (isCur) NeonUi.label(c, if (avail) "★" else "\uD83D\uDD12", r.right - 12f, r.top + 16f, 11f, if (avail) gold else Color.rgb(148, 163, 184), NeonUi.black, Paint.Align.CENTER, 0f, p)
            }
            day++
        }
        y = gridTop + 8 * (ch + gap)
        recoverHits.clear(); cancelHit.setEmpty()
        val pend = DailyStore.pending(ctx); val recDay = DailyStore.recoveringDay(ctx)
        if (pend.isNotEmpty() || recDay > 0) {  // dailyPendingSection: missed days, each recovered by watching RECOVER_ADS ads
            y += 6f
            NeonUi.label(c, a("daily_pending_title"), if (rtl) R else L, y + 14f, 13f, purple, NeonUi.black, al, 0f, p); y += 26f
            if (recDay > 0) {
                val rb = RectF(L - 2f, y, R + 2f, y + 112f)
                NeonUi.round(c, rb, 14f, Color.rgb(26, 22, 10), Color.argb(170, 255, 209, 102), 1.4f, p)
                NeonUi.label(c, "\uD83D\uDCFA " + a("daily_recovering"), if (rtl) rb.right - 12f else rb.left + 12f, rb.top + 22f, 13f, gold, NeonUi.black, al, 0f, p)
                NeonUi.label(c, DailyStore.recoveringAds(ctx).toString() + " / " + DailyStore.RECOVER_ADS, if (rtl) rb.left + 12f else rb.right - 12f, rb.top + 22f, 13f, gold, NeonUi.mono, ar, 0f, p)
                val rp = pend.firstOrNull { it.day == recDay }
                NeonUi.label(c, s("daily_day_short") + " " + recDay + " · +" + (rp?.shards ?: 0), rb.centerX(), rb.top + 42f, 12f, Color.rgb(174, 185, 213), NeonUi.black, Paint.Align.CENTER, 0f, p)
                for (i in 0 until DailyStore.RECOVER_ADS) {
                    val px = rb.centerX() - (DailyStore.RECOVER_ADS * 26f) / 2f + i * 26f + 3f
                    p.reset(); p.isAntiAlias = true; p.color = if (i < DailyStore.recoveringAds(ctx)) Color.rgb(77, 255, 184) else Color.rgb(40, 52, 78)
                    c.drawRoundRect(RectF(px, rb.top + 52f, px + 20f, rb.top + 58f), 3f, 3f, p)
                }
                cancelHit.set(rb.centerX() - 70f, rb.top + 68f, rb.centerX() + 70f, rb.top + 100f)
                NeonUi.round(c, cancelHit, 10f, Color.rgb(35, 12, 24), Color.argb(150, 255, 77, 109), 1f, p)
                NeonUi.label(c, "\u2715 " + a("daily_cancel"), cancelHit.centerX(), cancelHit.centerY() + 5f, 12f, Color.rgb(255, 120, 140), NeonUi.black, Paint.Align.CENTER, 0f, p)
                y += 122f
            } else for (pd in pend) {
                val ib = RectF(L - 2f, y, R + 2f, y + 52f)
                NeonUi.round(c, ib, 14f, Color.rgb(14, 18, 40), dim(DailyStore.color(pd.day), .5f), 1.2f, p)
                NeonIcons.draw(c, if (pd.isBig) "trophy" else "gem", if (rtl) ib.right - 22f else ib.left + 22f, ib.centerY(), 20f, DailyStore.color(pd.day), p)
                NeonUi.label(c, s("daily_day_short") + " " + pd.day, if (rtl) ib.right - 42f else ib.left + 42f, ib.top + 21f, 11f, Color.rgb(174, 185, 213), NeonUi.black, al, 0f, p)
                NeonUi.label(c, "+" + pd.shards, if (rtl) ib.right - 42f else ib.left + 42f, ib.top + 40f, 14f, gold, NeonUi.mono, al, 0f, p)
                val br = RectF(if (rtl) ib.left + 8f else ib.right - 140f, ib.top + 8f, if (rtl) ib.left + 140f else ib.right - 8f, ib.bottom - 8f)
                NeonUi.round(c, br, 10f, Color.rgb(36, 26, 80), dim(purple, .6f), 1f, p)
                NeonUi.label(c, "\uD83D\uDCFA " + a("daily_recover") + " (" + DailyStore.RECOVER_ADS + ")", br.centerX(), br.centerY() + 5f, 11.5f, Color.rgb(200, 165, 255), NeonUi.black, Paint.Align.CENTER, 0f, p)
                recoverHits.add(br to pd.day)
                y += 60f
            }
        }
        maxScroll = maxOf(0f, y + scroll - (card.bottom - 10f))
        c.restore()
        // claim button
        val ready = avail
        if (ready) {
            p.reset(); p.isAntiAlias = true
            p.shader = android.graphics.LinearGradient(claimHit.left, 0f, claimHit.right, 0f, Color.rgb(255, 209, 102), Color.rgb(255, 159, 67), android.graphics.Shader.TileMode.CLAMP)
            c.drawRoundRect(claimHit, 18f, 18f, p); p.shader = null
            NeonIcons.draw(c, "gem", claimHit.centerX() - 66f, claimHit.centerY(), 18f, NeonUi.cyan, p)
            NeonUi.label(c, s("daily_claim") + " \u202A(+" + DailyStore.reward(cur).let { (it * (1 + DailyStore.bonusPct(DailyStore.nextStreak(ctx)))).let { v -> Math.round(v).toInt() } } + ")\u202C", claimHit.centerX() + 8f, claimHit.centerY() + 6f, 17f, Color.rgb(20, 12, 0), NeonUi.black, Paint.Align.CENTER, 0f, p)
        } else {
            NeonUi.round(c, claimHit, 18f, Color.rgb(20, 26, 44), Color.rgb(40, 52, 78), 1.2f, p)
            NeonUi.label(c, "⏱ " + x("daily_wait_short"), claimHit.centerX(), claimHit.centerY() + 6f, 16f, Color.rgb(122, 136, 165), NeonUi.black, Paint.Align.CENTER, 0f, p)
        }
        if (System.currentTimeMillis() < toastUntil) {
            val tr = RectF(100f, lh - 120f, 260f, lh - 84f)
            NeonUi.round(c, tr, 18f, Color.argb(235, 12, 20, 40), NeonUi.border, 1f, p)
            NeonUi.label(c, toast, 180f, tr.centerY() + 5f, 14f, NeonUi.gold, NeonUi.black, Paint.Align.CENTER, 0f, p)
        }
        if (!avail || System.currentTimeMillis() < toastUntil) postInvalidateDelayed(500)
        c.restore()
    }

    private fun handlerPost(ms: Long, f: () -> Unit) { postDelayed({ f() }, ms) }
    private fun act() = context as? android.app.Activity

    /** dailyDoubleWithAd: one rewarded ad doubles today's claim (adds the amount once more). */
    private fun doubleWithAd() {
        val ac = act() ?: return
        if (adBusy || DailyStore.bonus(context) <= 0) return
        adBusy = true; invalidate()
        AdsBridge.showRewarded(ac) { ok, _ ->
            adBusy = false
            if (ok) { val n = DailyStore.takeBonus(context); NativeAudio.sfx("achievement"); say("\uD83D\uDCFA ×2  \uD83D\uDC8E +$n") } else invalidate()
        }
    }

    /** dailyRecoverPlayNextAd: RECOVER_ADS ads in a row; a failed ad cancels the recovery; the last one pays the day. */
    private fun recoverNextAd() {
        val ac = act() ?: return
        if (DailyStore.recoveringDay(context) == 0) return
        if (DailyStore.recoveringAds(context) >= DailyStore.RECOVER_ADS) {
            val g = DailyStore.completeRecover(context); NativeAudio.sfx("achievement"); UiSound.coin()
            say("\uD83C\uDF89 +$g (" + a("daily_recovered") + ")"); return
        }
        AdsBridge.showRewarded(ac) { ok, _ ->
            if (DailyStore.recoveringDay(context) == 0) return@showRewarded
            if (ok) { DailyStore.adWatched(context); invalidate(); handlerPost(400) { recoverNextAd() } }
            else { say("\u274C " + a("daily_recover_cancelled")); DailyStore.cancelRecover(context); UiSound.error() }
        }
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
                val x = e.x / scale; val y = e.y / scale
                if (closeHit.contains(x, y)) { if (DailyStore.recoveringDay(context) > 0) say("\u23F3 " + a("daily_recover_in_progress")) else UiSound.closeThen(onClose) }
                else if (!dblHit.isEmpty && dblHit.contains(x, y)) doubleWithAd()
                else if (!cancelHit.isEmpty && cancelHit.contains(x, y)) { DailyStore.cancelRecover(context); UiSound.error(); invalidate() }
                else if (recoverHits.any { it.first.contains(x, y) && y > 68f && y < height / scale - 72f }) {
                    val day = recoverHits.first { it.first.contains(x, y) }.second
                    if (DailyStore.recoveringDay(context) > 0) say("\u23F3 " + a("daily_recover_in_progress")) else { DailyStore.startRecover(context, day); invalidate(); handlerPost(300) { recoverNextAd() } }
                }
                else if (claimHit.contains(x, y)) {
                    val dayBefore = DailyStore.currentDay(context)
                    val g = DailyStore.claim(context)
                    if (g > 0) { NativeAudio.sfx(if ((dayBefore - 1) % 7 == 6) "streak_milestone" else "achievement"); UiSound.coin() } else UiSound.error()  // daily.js: big day / normal day, then coin
                    if (g > 0) { toast = "+$g"; toastUntil = System.currentTimeMillis() + 1800 }
                    invalidate()
                }
            }
        }
        return true
    }
}
