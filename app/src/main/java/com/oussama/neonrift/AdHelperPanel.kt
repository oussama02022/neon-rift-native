package com.oussama.neonrift

import android.app.Activity
import android.graphics.Color
import android.graphics.drawable.GradientDrawable
import android.view.Gravity
import android.view.View
import android.widget.FrameLayout
import android.widget.LinearLayout
import android.widget.TextView
import android.widget.Toast

/** adHelper.js panel (#adHelperPanel): free shards (15..30) and the x1.5 shard boost for the next endless run, each behind a rewarded ad,
 *  with the daily cap (8) and the 5 s cooldown shown in the footer. [onClose] lets the menu refresh its shard counter. */
class AdHelperPanel(private val act: Activity, private val lang: String, private val onClose: () -> Unit) : FrameLayout(act) {
    private val d = resources.displayMetrics.density
    private fun dp(v: Int) = (v * d).toInt()
    private fun s(k: String) = AdHelperStrings.t(lang, k)
    private var busy = false
    private val rtl = lang == "ar"

    private val title = tv(18f, NeonUi.text, true)
    private val sub = tv(12f, Color.rgb(148, 163, 184), false)
    private val giftT = tv(15f, NeonUi.text, true); private val giftS = tv(12f, NeonUi.gold, false)
    private val boostT = tv(15f, NeonUi.text, true); private val boostS = tv(12f, NeonUi.gold, false)
    private val foot = tv(11f, Color.rgb(100, 116, 139), false)
    private lateinit var giftRow: View
    private lateinit var boostRow: View
    private val tick = object : Runnable { override fun run() { refresh(); postDelayed(this, 1000) } }

    private fun tv(size: Float, color: Int, bold: Boolean) = TextView(act).apply {
        textSize = size; setTextColor(color); typeface = if (bold) NeonUi.black else NeonUi.bold; gravity = if (rtl) Gravity.END else Gravity.START
    }
    private fun box(fill: Int, stroke: Int, r: Int) = GradientDrawable().apply { cornerRadius = dp(r).toFloat(); setColor(fill); setStroke(maxOf(1, d.toInt()), stroke) }

    init {
        setBackgroundColor(0xCC05080F.toInt()); isClickable = true
        setOnClickListener { close() }
        val card = LinearLayout(act).apply {
            orientation = LinearLayout.VERTICAL; setPadding(dp(18), dp(18), dp(18), dp(16))
            background = box(NeonUi.panel, NeonUi.cyan and 0x00FFFFFF or 0x66000000, 18); isClickable = true
        }
        val head = LinearLayout(act).apply { orientation = LinearLayout.HORIZONTAL; gravity = Gravity.CENTER_VERTICAL }
        val x = tv(18f, Color.rgb(148, 163, 184), true).apply { text = "✕"; gravity = Gravity.CENTER; setOnClickListener { close() } }
        title.layoutParams = LinearLayout.LayoutParams(0, -2, 1f)
        if (rtl) { head.addView(x, LinearLayout.LayoutParams(dp(36), dp(36))); head.addView(title) } else { head.addView(title); head.addView(x, LinearLayout.LayoutParams(dp(36), dp(36))) }
        card.addView(head); card.addView(sub, LinearLayout.LayoutParams(-1, -2).apply { topMargin = dp(2); bottomMargin = dp(12) })
        giftRow = offer("💎", giftT, giftS) { offerGift() }
        boostRow = offer("⚡", boostT, boostS) { offerBoost() }
        card.addView(giftRow, LinearLayout.LayoutParams(-1, -2).apply { bottomMargin = dp(8) })
        card.addView(boostRow, LinearLayout.LayoutParams(-1, -2))
        card.addView(foot, LinearLayout.LayoutParams(-1, -2).apply { topMargin = dp(12) })
        addView(card, LayoutParams(minOf(dp(380), resources.displayMetrics.widthPixels - dp(32)), -2, Gravity.CENTER))
        refresh()
    }

    private fun offer(icon: String, t: TextView, st: TextView, click: () -> Unit): View {
        val row = LinearLayout(act).apply {
            orientation = LinearLayout.HORIZONTAL; gravity = Gravity.CENTER_VERTICAL; setPadding(dp(14), dp(12), dp(14), dp(12))
            background = box(Color.rgb(5, 8, 15), NeonUi.border, 14); setOnClickListener { click() }
        }
        val ico = tv(24f, Color.WHITE, true).apply { text = icon; gravity = Gravity.CENTER }
        val col = LinearLayout(act).apply { orientation = LinearLayout.VERTICAL }
        col.addView(t); col.addView(st)
        val lp = LinearLayout.LayoutParams(0, -2, 1f).apply { if (rtl) rightMargin = dp(12) else leftMargin = dp(12) }
        if (rtl) { row.addView(col, lp); row.addView(ico, LinearLayout.LayoutParams(dp(40), -2)) } else { row.addView(ico, LinearLayout.LayoutParams(dp(40), -2)); row.addView(col, lp) }
        return row
    }

    override fun onAttachedToWindow() { super.onAttachedToWindow(); UiSound.open(); postDelayed(tick, 1000) }
    override fun onDetachedFromWindow() { removeCallbacks(tick); super.onDetachedFromWindow() }

    private fun close() { removeCallbacks(tick); (parent as? android.view.ViewGroup)?.removeView(this); onClose() }
    private fun toast(m: String) = Toast.makeText(act, m, Toast.LENGTH_SHORT).show()

    /** run(): daily cap + cooldown checks, then the rewarded ad; [onReward] only when the ad reports the reward as earned. */
    private fun run(onReward: () -> Unit) {
        if (busy) return
        if (AdHelperStore.remaining(act) <= 0) { toast("⏳ " + s("adh_cap")); return }
        val cd = AdHelperStore.cooldownLeft(act)
        if (cd > 0) { toast("⏳ " + s("adh_wait").replace("{n}", cd.toString())); return }
        busy = true; refresh()
        AdsBridge.showRewarded(act) { ok, _ ->
            busy = false
            if (ok) { AdHelperStore.recordOffer(act); onReward() }
            refresh()
        }
    }

    private fun offerGift() = run {
        val n = AdHelperStore.giftAmount()
        MetaStore.addShards(act, n)
        UiSound.coin(); toast("💎 +$n")
    }

    private fun offerBoost() {
        if (AdHelperStore.armed(act)) { toast("⚡ " + s("adh_boost_armed")); return }
        run { AdHelperStore.setArmed(act, true); toast("⚡ " + s("adh_boost_on")) }
    }

    private fun refresh() {
        title.text = "📺 " + s("adh_title"); sub.text = s("adh_sub")
        giftT.text = s("adh_gift"); giftS.text = "💎 +${AdHelperStore.GIFT_MIN} – ${AdHelperStore.GIFT_MAX}"
        boostT.text = s("adh_boost"); boostS.text = if (AdHelperStore.armed(act)) "✓ " + s("adh_armed") else s("adh_boost_desc")
        val cd = AdHelperStore.cooldownLeft(act)
        foot.text = s("adh_left").replace("{n}", AdHelperStore.remaining(act).toString()).replace("{m}", AdHelperStore.DAILY_CAP.toString()) + if (cd > 0) "  ·  ⏳ ${cd}s" else ""
        val off = busy || AdHelperStore.remaining(act) <= 0 || cd > 0
        giftRow.alpha = if (off) .45f else 1f; boostRow.alpha = if (off) .45f else 1f
    }
}
