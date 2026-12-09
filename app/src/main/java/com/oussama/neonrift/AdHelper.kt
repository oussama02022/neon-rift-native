package com.oussama.neonrift

import android.app.Activity
import android.content.Context
import android.graphics.*
import android.graphics.drawable.GradientDrawable
import android.os.Handler
import android.os.Looper
import android.view.Gravity
import android.view.MotionEvent
import android.view.View
import android.widget.FrameLayout
import android.widget.LinearLayout
import android.widget.TextView
import android.widget.Toast
import java.util.Calendar

/** Port of js/ui/adHelper.js: free shards gift (15–30) and ×1.5 shards boost for the next run, both for a rewarded ad.
 *  Daily cap 8 shows, 5 s cooldown between shows; state kept in SharedPreferences (the original used localStorage). */
object AdHelperStore {
    const val DAILY_CAP = 8
    const val COOLDOWN_MS = 5000L
    const val BOOST_MULT = 1.5
    const val GIFT_MIN = 15
    const val GIFT_MAX = 30
    private fun p(c: Context) = c.getSharedPreferences("neon_adhelper_v1", Context.MODE_PRIVATE)
    // trusted clock (SecurityGuard.trustedNow): rolling the phone's date back must not reset the daily cap or the cooldown
    private fun now(c: Context) = SecurityGuard.trustedNow(c)
    private fun today(c: Context): String { val d = Calendar.getInstance().apply { timeInMillis = now(c) }; return "${d.get(Calendar.YEAR)}-${d.get(Calendar.MONTH) + 1}-${d.get(Calendar.DAY_OF_MONTH)}" }
    private fun roll(c: Context) { if (p(c).getString("date", "") != today(c)) p(c).edit().putString("date", today(c)).putInt("count", 0).apply() }
    fun remaining(c: Context): Int { roll(c); return maxOf(0, DAILY_CAP - p(c).getInt("count", 0)) }
    fun cooldownLeft(c: Context): Int = maxOf(0, Math.ceil((p(c).getLong("lastAt", 0L) + COOLDOWN_MS - now(c)) / 1000.0).toInt())
    fun boostArmed(c: Context) = p(c).getBoolean("boostArmed", false)
    fun setBoostArmed(c: Context, v: Boolean) { p(c).edit().putBoolean("boostArmed", v).apply(); SecurityGuard.sign(c) }
    fun used(c: Context) { roll(c); p(c).edit().putInt("count", p(c).getInt("count", 0) + 1).putLong("lastAt", now(c)).apply(); SecurityGuard.sign(c) }
    fun giftAmount() = GIFT_MIN + (Math.random() * (GIFT_MAX - GIFT_MIN + 1)).toInt()
}

/** Gold ring button at the top-left of the main menu (original #adhCorner / .menu-corner-left). */
class AdHelperCornerView(ctx: Context, private val onTap: () -> Unit) : View(ctx) {
    private val d = resources.displayMetrics.density
    private val size = 40 * d
    private val p = Paint(Paint.ANTI_ALIAS_FLAG)
    private var down = false
    override fun onMeasure(w: Int, h: Int) = setMeasuredDimension((size + 2).toInt(), (size + 2).toInt())
    override fun onDraw(c: Canvas) {
        val cx = 1 + size / 2; val cy = cx
        c.save(); val sc = if (down) .93f else 1f; c.scale(sc, sc, cx, cy)
        p.reset(); p.isAntiAlias = true; p.color = 0x33FFD166; p.maskFilter = BlurMaskFilter(6 * d, BlurMaskFilter.Blur.OUTER); c.drawCircle(cx, cy, size / 2, p)
        p.reset(); p.isAntiAlias = true; p.color = 0xFF010204.toInt(); c.drawCircle(cx, cy, size / 2, p)
        p.reset(); p.isAntiAlias = true; p.style = Paint.Style.STROKE; p.strokeWidth = 1.5f * d; p.color = 0x99FFD166.toInt(); c.drawCircle(cx, cy, size / 2 - .75f * d, p)
        p.reset(); p.isAntiAlias = true; p.textAlign = Paint.Align.CENTER; p.textSize = 19 * d; c.drawText("📺", cx, cy + 7 * d, p)
        c.restore()
    }
    override fun onTouchEvent(e: MotionEvent): Boolean {
        when (e.actionMasked) {
            MotionEvent.ACTION_DOWN -> { down = true; invalidate() }
            MotionEvent.ACTION_UP -> { val hit = down && e.x in 0f..width.toFloat() && e.y in 0f..height.toFloat(); down = false; invalidate(); if (hit) { UiSound.open(); onTap() } }
            MotionEvent.ACTION_CANCEL -> { down = false; invalidate() }
        }
        return true
    }
}

/** #adHelperPanel: "Ad Helper" card with the gift and boost offers, "Left today: n/8" footer and the cooldown. */
class AdHelperPanel(private val act: Activity, private val lang: String, private val onClose: () -> Unit) : FrameLayout(act) {
    private val d = resources.displayMetrics.density
    private fun dp(v: Int) = (v * d).toInt()
    private fun T(k: String) = AdHelperStrings.t(lang, k)
    private val handler = Handler(Looper.getMainLooper())
    private var busy = false
    private val foot: TextView
    private val giftS: TextView; private val boostS: TextView
    private val giftRow: View; private val boostRow: View
    private val tick = object : Runnable { override fun run() { refresh(); handler.postDelayed(this, 1000) } }

    private fun tv(t: String, sp: Float, col: Int, bold: Boolean = false) = TextView(act).apply { text = t; textSize = sp; setTextColor(col); if (bold) setTypeface(typeface, Typeface.BOLD) }
    private fun bg(fill: Int, stroke: Int, r: Int) = GradientDrawable().apply { setColor(fill); setStroke(maxOf(1, dp(1)), stroke); cornerRadius = dp(r).toFloat() }
    private fun offer(icon: String, title: String, sub: TextView, onClick: () -> Unit): View {
        val row = LinearLayout(act).apply {
            orientation = LinearLayout.HORIZONTAL; gravity = Gravity.CENTER_VERTICAL; setPadding(dp(14), dp(13), dp(14), dp(13))
            background = bg(0xFF010204.toInt(), 0x55FFD166, 14); isClickable = true; setOnClickListener { onClick() }
        }
        val ico = tv(icon, 22f, Color.WHITE).apply { gravity = Gravity.CENTER; background = bg(0x22FFD166, 0x44FFD166, 12) }
        row.addView(ico, LinearLayout.LayoutParams(dp(44), dp(44)))
        val col = LinearLayout(act).apply { orientation = LinearLayout.VERTICAL; setPadding(dp(12), 0, dp(12), 0) }
        col.addView(tv(title, 15f, 0xFFE0F2FE.toInt(), true)); col.addView(sub)
        row.addView(col, LinearLayout.LayoutParams(0, -2, 1f))
        return row
    }

    init {
        setBackgroundColor(0xB8000000.toInt()); isClickable = true
        setOnClickListener { close() }
        val card = LinearLayout(act).apply {
            orientation = LinearLayout.VERTICAL; setPadding(dp(18), dp(20), dp(18), dp(16)); isClickable = true
            background = bg(0xF70D142C.toInt(), 0x66FFD166, 22)
        }
        card.addView(tv("📺 " + T("adh_title"), 20f, 0xFFFFD166.toInt(), true).apply { gravity = Gravity.CENTER })
        card.addView(tv(T("adh_sub"), 13f, 0xFF94A3B8.toInt()).apply { gravity = Gravity.CENTER; setPadding(0, dp(4), 0, dp(14)) })
        giftS = tv("", 12f, 0xFFFFD166.toInt()); boostS = tv("", 12f, 0xFFFFD166.toInt())
        giftRow = offer("💎", T("adh_gift"), giftS) { offerGift() }
        boostRow = offer("⚡", T("adh_boost"), boostS) { offerBoost() }
        card.addView(giftRow); card.addView(boostRow, LinearLayout.LayoutParams(-1, -2).apply { topMargin = dp(10) })
        if (AdsBridge.privacyOptionsRequired(act)) {  // UMP privacy options entry (required for EEA/UK users)
            card.addView(tv("\uD83D\uDD12 " + privacyLabel(), 12f, 0xFF94A3B8.toInt()).apply {
                gravity = Gravity.CENTER; setPadding(0, dp(12), 0, 0); setOnClickListener { AdsBridge.showPrivacyOptions(act) }
            })
        }
        foot = tv("", 12f, 0xFF94A3B8.toInt()).apply { gravity = Gravity.CENTER; setPadding(0, dp(12), 0, 0) }
        card.addView(foot)
        addView(card, LayoutParams(minOf(dp(420), (resources.displayMetrics.widthPixels * .94f).toInt()), -2, Gravity.CENTER))
        refresh()
    }

    override fun onAttachedToWindow() { super.onAttachedToWindow(); handler.post(tick) }
    override fun onDetachedFromWindow() { handler.removeCallbacks(tick); super.onDetachedFromWindow() }
    private fun close() { handler.removeCallbacks(tick); onClose() }
    private fun privacyLabel() = when (lang) {
        "ar" -> "خيارات خصوصية الإعلانات"; "es" -> "Privacidad de anuncios"; "fr" -> "Confidentialité des pubs"; "de" -> "Werbe-Datenschutz"
        "pt" -> "Privacidade de anúncios"; "ru" -> "Конфиденциальность рекламы"; "tr" -> "Reklam gizliliği"; "id" -> "Privasi iklan"
        "zh" -> "广告隐私选项"; "ja" -> "広告のプライバシー"; "hi" -> "विज्ञापन गोपनीयता"; else -> "Ad privacy options" }
    private fun toast(s: String) = Toast.makeText(act, s, Toast.LENGTH_SHORT).show()

    private fun refresh() {
        giftS.text = "💎 +${AdHelperStore.GIFT_MIN} – ${AdHelperStore.GIFT_MAX}"
        boostS.text = if (AdHelperStore.boostArmed(act)) "✓ " + T("adh_armed") else T("adh_boost_desc")
        val cd = AdHelperStore.cooldownLeft(act)
        foot.text = T("adh_left").replace("{n}", AdHelperStore.remaining(act).toString()).replace("{m}", AdHelperStore.DAILY_CAP.toString()) + (if (cd > 0) "  ·  ⏳ ${cd}s" else "")
        val off = busy || AdHelperStore.remaining(act) <= 0 || cd > 0
        giftRow.alpha = if (off) .45f else 1f; boostRow.alpha = if (off) .45f else 1f
    }

    /** adHelper.run: daily cap + cooldown checks, then the rewarded ad, then [onReward]. */
    private fun run(onReward: () -> Unit) {
        if (busy) return
        if (AdHelperStore.remaining(act) <= 0) { toast("⏳ " + T("adh_cap")); return }
        val cd = AdHelperStore.cooldownLeft(act)
        if (cd > 0) { toast("⏳ " + T("adh_wait").replace("{n}", cd.toString())); return }
        busy = true; refresh()
        AdsBridge.showRewarded(act) { ok, _ ->
            busy = false
            if (ok) { AdHelperStore.used(act); onReward() }
            refresh()
        }
    }

    private fun offerGift() = run {
        val n = AdHelperStore.giftAmount()
        MetaStore.addShards(act, n)
        toast("💎 +$n")
    }

    private fun offerBoost() {
        if (AdHelperStore.boostArmed(act)) { toast("⚡ " + T("adh_boost_armed")); return }
        run { AdHelperStore.setBoostArmed(act, true); toast("⚡ " + T("adh_boost_on")) }
    }
}
