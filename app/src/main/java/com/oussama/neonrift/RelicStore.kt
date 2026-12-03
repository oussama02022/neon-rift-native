package com.oussama.neonrift

import android.content.Context

/** Owned relics and the 3 permanent equip slots (original state.relics.permanent). Indices follow RelicData.list == kRelics in the core. */
object RelicStore {
    const val SLOTS = 3
    private fun p(c: Context) = c.getSharedPreferences("neon_relics", Context.MODE_PRIVATE)
    fun owned(c: Context, id: String) = p(c).getBoolean("own_$id", false)
    fun equipped(c: Context, id: String) = p(c).getBoolean("eq_$id", false)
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
