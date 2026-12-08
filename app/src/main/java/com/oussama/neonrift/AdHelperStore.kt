package com.oussama.neonrift

import android.content.Context

/** adHelper.js state (localStorage `neon_adhelper_v1`): daily reward-ad counter, cooldown and the armed x1.5 run boost. */
object AdHelperStore {
    const val DAILY_CAP = 8          // max offers per day
    const val COOLDOWN_MS = 5000L    // between two offers
    const val BOOST_MULT = 1.5       // shard multiplier for the boosted run
    const val GIFT_MIN = 15
    const val GIFT_MAX = 30

    private fun p(c: Context) = c.getSharedPreferences("neon_adhelper_v1", Context.MODE_PRIVATE)
    private fun today(): String { val d = java.util.Calendar.getInstance(); return "${d.get(java.util.Calendar.YEAR)}-${d.get(java.util.Calendar.MONTH) + 1}-${d.get(java.util.Calendar.DAY_OF_MONTH)}" }

    private fun rollDay(c: Context) { if (p(c).getString("date", "") != today()) p(c).edit().putString("date", today()).putInt("count", 0).apply() }
    fun remaining(c: Context): Int { rollDay(c); return maxOf(0, DAILY_CAP - p(c).getInt("count", 0)) }
    fun cooldownLeft(c: Context): Int = maxOf(0, Math.ceil((p(c).getLong("lastAt", 0L) + COOLDOWN_MS - System.currentTimeMillis()) / 1000.0).toInt())
    fun armed(c: Context): Boolean = p(c).getBoolean("boostArmed", false)
    fun setArmed(c: Context, v: Boolean) { p(c).edit().putBoolean("boostArmed", v).apply() }
    /** Counts one watched offer (daily counter + cooldown start). */
    fun recordOffer(c: Context) { rollDay(c); p(c).edit().putInt("count", p(c).getInt("count", 0) + 1).putLong("lastAt", System.currentTimeMillis()).apply() }
    /** giftAmount(): random 15..30. */
    fun giftAmount(): Int = GIFT_MIN + (Math.random() * (GIFT_MAX - GIFT_MIN + 1)).toInt()
}
