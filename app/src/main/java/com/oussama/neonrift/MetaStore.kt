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
        AchStore.purchase(c)
        return true
    }

    /** Original economy (endless.js / extras.js): 0.5 per wave started after wave 1, plus 4 + 0.25*wave for every boss wave (w % 5 == 0) cleared, times the lootShard multiplier (+5%/level). */
    fun runReward(c: Context, wave: Int): Int {
        var sum = 0.0
        for (w in 2..wave) sum += 0.5
        var w = 5; while (w < wave) { sum += 4 + w * 0.25; w += 5 }
        return (sum * (1 + 0.05 * level(c, "lootShard")) * RelicStore.shardMul(c) * skinShardMul(c) * NgPlus.shardMul(c)).toInt()  // storyLevelComplete: ngMult.shards
    }

    /** skinAbilities.js "midas": the golden skin earns 25% more shards. */
    private fun skinShardMul(c: Context): Double = if (SkinStore.equipped(c) == "golden") 1.25 else 1.0

    /** Story level won (story.js): floor((5 + chapter) / 2) shards, times the lootShard multiplier. */
    fun storyReward(c: Context, level: Int): Int {
        val chapter = (level - 1) / 10 + 1
        return (((5 + chapter) / 2) * (1 + 0.05 * level(c, "lootShard")) * RelicStore.shardMul(c) * skinShardMul(c)).toInt()
    }
}
