package com.oussama.neonrift

import android.content.Context

/** Achievement progress derived from persisted stats; claimed flags and lifetime kills live in "neon_ach". */
object AchStore {
    private fun p(c: Context) = c.getSharedPreferences("neon_ach", Context.MODE_PRIVATE)
    fun totalKills(c: Context) = p(c).getInt("kills", 0)
    fun addKills(c: Context, n: Int) { if (n > 0) p(c).edit().putInt("kills", totalKills(c) + n).apply() }
    fun claimed(c: Context, id: String) = p(c).getBoolean("claimed_$id", false)
    fun reward(a: AchData.Ach) = a.reward / 2

    fun progress(c: Context, a: AchData.Ach): Int = when (a.category) {
        "wave" -> c.getSharedPreferences("neon_rift", Context.MODE_PRIVATE).getInt("best_wave", 1)
        "kills" -> totalKills(c)
        "shards" -> MetaStore.totalEarned(c)
        "story" -> (1..200).count { StoryStore.stars(c, it) > 0 }
        "stars" -> (1..200).sumOf { StoryStore.stars(c, it) }
        else -> 0
    }

    fun done(c: Context, a: AchData.Ach) = progress(c, a) >= a.target
    fun claimable(c: Context) = AchData.list.count { done(c, it) && !claimed(c, it.id) }

    fun claim(c: Context, a: AchData.Ach): Boolean {
        if (!done(c, a) || claimed(c, a.id)) return false
        p(c).edit().putBoolean("claimed_${a.id}", true).apply()
        MetaStore.addShards(c, reward(a))
        return true
    }
}
