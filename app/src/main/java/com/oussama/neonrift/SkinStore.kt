package com.oussama.neonrift

import android.content.Context

/** Owned / equipped player skins (original state.ownedSkins / currentSkin). */
object SkinStore {
    private fun p(c: Context) = c.getSharedPreferences("neon_meta", Context.MODE_PRIVATE)
    fun owned(c: Context, id: String): Boolean = id == "default" || p(c).getBoolean("skin_$id", false)
    fun equipped(c: Context): String = p(c).getString("skin_equipped", "default") ?: "default"
    fun equip(c: Context, id: String) { if (owned(c, id)) p(c).edit().putString("skin_equipped", id).apply() }
    fun unlockByAds(c: Context, id: String) { p(c).edit().putBoolean("skin_$id", true).apply(); AchStore.purchase(c) }
    fun buy(c: Context, s: SkinData.Skin): Boolean {
        if (s.ad > 0 || MetaStore.shards(c) < s.price) return false
        MetaStore.addShards(c, -s.price)
        p(c).edit().putBoolean("skin_${s.id}", true).apply()
        AchStore.purchase(c)
        return true
    }
}
