package com.oussama.neonrift

import android.content.Context

/** info.js infoMarkSeen / infoIsSeen: enemy and boss types ever met (bit masks from the core, OR-ed and persisted). */
object InfoSeen {
    private const val PREF = "neon_seen_v1"
    var enemies = 0L; var bosses = 0L; var storyBosses = 0L
    private var loaded = false
    private fun load(ctx: Context) {
        if (loaded) return
        val sp = ctx.getSharedPreferences(PREF, Context.MODE_PRIVATE)
        enemies = sp.getLong("enemies", 0L); bosses = sp.getLong("bosses", 0L); storyBosses = sp.getLong("storyBosses", 0L)
        loaded = true
    }
    fun get(ctx: Context) = load(ctx)
    /** Merge core masks; saves only when something new appeared. */
    fun merge(ctx: Context, m: LongArray?) {
        if (m == null || m.size < 3) return
        load(ctx)
        val e = enemies or m[0]; val b = bosses or m[1]; val s = storyBosses or m[2]
        if (e == enemies && b == bosses && s == storyBosses) return
        enemies = e; bosses = b; storyBosses = s
        ctx.getSharedPreferences(PREF, Context.MODE_PRIVATE).edit().putLong("enemies", e).putLong("bosses", b).putLong("storyBosses", s).apply()
    }
    private fun cnt(v: Long, n: Int) = (0 until n).count { v and (1L shl it) != 0L }
    fun enemyCount(n: Int) = cnt(enemies, n)
    fun bossCount(n: Int) = cnt(bosses, n)
}
