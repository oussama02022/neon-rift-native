package com.oussama.neonrift

import android.content.Context

/** Owned companions and the single active one (index into CompData.list == kCompanions, or -1 for none). */
object CompStore {
    private fun p(c: Context) = c.getSharedPreferences("neon_comps", Context.MODE_PRIVATE)
    fun owned(c: Context, id: String) = p(c).getBoolean("own_$id", false)
    fun active(c: Context): String = p(c).getString("active", "") ?: ""
    fun activeIndex(c: Context): Int = CompData.list.indexOfFirst { it.id == active(c) }

    fun buy(c: Context, k: CompData.Comp): Boolean {
        if (owned(c, k.id) || MetaStore.shards(c) < k.price) return false
        MetaStore.addShards(c, -k.price)
        p(c).edit().putBoolean("own_${k.id}", true).apply()
        return true
    }
    /** Selects the companion, or clears the selection when it is already active. */
    fun toggle(c: Context, k: CompData.Comp): Boolean {
        if (!owned(c, k.id)) return false
        p(c).edit().putString("active", if (active(c) == k.id) "" else k.id).apply()
        return true
    }
}
