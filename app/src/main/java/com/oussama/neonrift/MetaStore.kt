package com.oussama.neonrift

import android.content.Context

/** Persistent meta progression: shard currency and permanent shop upgrade levels (SharedPreferences "neon_meta" + legacy "shards" in the default prefs). */
object MetaStore {
    private fun p(c: Context) = c.getSharedPreferences("neon_meta", Context.MODE_PRIVATE)
    private fun legacy(c: Context) = c.getSharedPreferences("neon_rift", Context.MODE_PRIVATE)

    fun shards(c: Context): Int = p(c).getInt("shards", legacy(c).getInt("shards", 0))
    fun addShards(c: Context, n: Int) { if (n != 0) p(c).edit().putInt("shards", (shards(c) + n).coerceAtLeast(0)).putInt("earned", totalEarned(c) + maxOf(n, 0)).apply() }
    fun totalEarned(c: Context): Int = p(c).getInt("earned", 0)
    fun level(c: Context, id: String): Int = p(c).getInt("up_$id", 0)

    /** Cost of the next level, or -1 when maxed. */
    fun cost(c: Context, u: MetaData.Upgrade): Int { val l = level(c, u.id); return if (l >= u.max) -1 else u.costs[l] }

    fun buy(c: Context, u: MetaData.Upgrade): Boolean {
        val cost = cost(c, u)
        if (cost < 0 || shards(c) < cost) return false
        p(c).edit().putInt("shards", shards(c) - cost).putInt("up_${u.id}", level(c, u.id) + 1).apply()
        return true
    }

    /** Shards earned from a run: wave and kills based, as a simple stand-in until the core reports loot shards. */
    fun runReward(wave: Int, kills: Int): Int = (wave * 2 + kills / 10).coerceAtLeast(1)
}
