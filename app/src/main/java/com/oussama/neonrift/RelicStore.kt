package com.oussama.neonrift

import android.content.Context

/** Owned relics and the 3 permanent equip slots (original state.relics.permanent). Indices follow RelicData.list == kRelics in the core. */
object RelicStore {
    const val SLOTS = 3
    private fun p(c: Context) = c.getSharedPreferences("neon_relics", Context.MODE_PRIVATE)
    /** Saves made with the earlier ids ("r_x") keep counting for the same relic. */
    private fun old(id: String) = "r_" + id.removePrefix("relic_")
    fun owned(c: Context, id: String) = p(c).getBoolean("own_$id", false) || p(c).getBoolean("own_${old(id)}", false)
    fun equipped(c: Context, id: String) = p(c).getBoolean("eq_$id", p(c).getBoolean("eq_${old(id)}", false))
    /** relicsGetShardMul: shard bonus of the equipped relic. */
    fun shardMul(c: Context): Double = if (equipped(c, "relic_shard_finder")) 1.0 + 0.15 * (1 + (level(c, "relic_shard_finder") - 1) * 0.25) else 1.0
    const val MAX_LEVEL = 3
    fun level(c: Context, id: String) = p(c).getInt("lvl_$id", 1).coerceIn(1, MAX_LEVEL)
    fun levels(c: Context): IntArray = IntArray(RelicData.list.size) { level(c, RelicData.list[it].id) }
    /** relicsUpgradeCost: price for level 2, twice the price for level 3; -1 at max level. */
    fun upgradeCost(c: Context, r: RelicData.Relic): Int = when (level(c, r.id)) { 1 -> r.price; 2 -> r.price * 2; else -> -1 }
    fun upgrade(c: Context, r: RelicData.Relic): Boolean {
        val cost = upgradeCost(c, r)
        if (!owned(c, r.id) || cost < 0 || MetaStore.shards(c) < cost) return false
        MetaStore.addShards(c, -cost)
        p(c).edit().putInt("lvl_${r.id}", level(c, r.id) + 1).apply()
        return true
    }
    fun equippedCount(c: Context) = RelicData.list.count { equipped(c, it.id) }

    fun buy(c: Context, r: RelicData.Relic): Boolean {
        if (owned(c, r.id) || MetaStore.shards(c) < r.price) return false
        MetaStore.addShards(c, -r.price)
        p(c).edit().putBoolean("own_${r.id}", true).apply()
        return true
    }

    /** Toggles equip; false when owned but all slots are in use. */
    fun toggle(c: Context, r: RelicData.Relic): Boolean {
        if (!owned(c, r.id)) return false
        if (equipped(c, r.id)) { p(c).edit().putBoolean("eq_${r.id}", false).apply(); return true }
        if (equippedCount(c) >= SLOTS) return false
        p(c).edit().putBoolean("eq_${r.id}", true).apply()
        return true
    }

    /** Indices into the native relic table for the equipped relics. */
    fun equippedIndices(c: Context): IntArray = RelicData.list.indices.filter { equipped(c, RelicData.list[it].id) }.toIntArray()
}
