package com.oussama.neonrift

import android.content.Context

/** Meta weapon upgrades (original metaBuyWeaponUpgrade): 5 levels per upgrade, costs 20/40/75/130/200 shards. */
object WeaponStore {
    private fun p(c: Context) = c.getSharedPreferences("neon_meta", Context.MODE_PRIVATE)
    fun level(c: Context, weaponId: String, key: String): Int = p(c).getInt("wu_${weaponId}_$key", 0).coerceIn(0, WeaponData.MAX)
    fun cost(level: Int): Int = if (level >= WeaponData.MAX) -1 else WeaponData.costs[level]
    fun total(c: Context, w: WeaponData.Weapon): Int = w.ups.sumOf { level(c, w.id, it.key) }
    fun buy(c: Context, w: WeaponData.Weapon, up: WeaponData.Up): Boolean {
        val l = level(c, w.id, up.key); val cost = cost(l)
        if (cost < 0 || MetaStore.shards(c) < cost) return false
        MetaStore.addShards(c, -cost)
        p(c).edit().putInt("wu_${w.id}_${up.key}", l + 1).apply()
        return true
    }
}
