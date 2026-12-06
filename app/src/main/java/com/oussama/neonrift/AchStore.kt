package com.oussama.neonrift

import android.content.Context

/** Achievement progress derived from persisted stats; claimed flags and lifetime kills live in "neon_ach". */
object AchStore {
    private fun p(c: Context) = c.getSharedPreferences("neon_ach", Context.MODE_PRIVATE)
    fun totalKills(c: Context) = p(c).getInt("kills", 0)
    fun addKills(c: Context, n: Int) { if (n > 0) p(c).edit().putInt("kills", totalKills(c) + n).apply() }
    fun claimed(c: Context, id: String) = p(c).getBoolean("claimed_$id", false)
    fun reward(a: AchData.Ach) = a.reward / 2

    // Lifetime stats of achievements.js (state.achievements.stats), fed from the native run counters at game over.
    private val wepIds = listOf("shotgun", "smg", "flame", "railgun", "cryo", "rocket", "disc", "chain", "swarm", "grenade", "sniper", "rift")  // native weapon order
    private fun geti(c: Context, k: String) = p(c).getInt(k, 0)
    private fun inc(c: Context, k: String, n: Int = 1) { if (n > 0) p(c).edit().putInt(k, geti(c, k) + n).apply() }
    /** [bossKills, nukes, noDamageWaves, weaponsUsedMask, bestLevel, weaponKills x12] from NativeGameView.runStats(). Call once per finished run. */
    fun addRun(c: Context, v: FloatArray) {
        if (v.size < 17) return
        val e = p(c).edit()
        e.putInt("boss", geti(c, "boss") + v[0].toInt()).putInt("nukes", geti(c, "nukes") + v[1].toInt())
            .putInt("nodmg", geti(c, "nodmg") + v[2].toInt()).putInt("wmask", geti(c, "wmask") or v[3].toInt())
            .putInt("bestLevel", maxOf(geti(c, "bestLevel"), v[4].toInt())).putBoolean("firstGame", true)
        for (i in 0 until 12) e.putInt("wk_$i", geti(c, "wk_$i") + v[5 + i].toInt())
        e.apply()
    }
    fun purchase(c: Context) = inc(c, "shop")     // shop_purchase (meta upgrades, skins, relics)
    fun adWatched(c: Context) = inc(c, "ads")      // ad_watched

    fun progress(c: Context, a: AchData.Ach): Int = when (a.category) {
        "boss" -> geti(c, "boss")
        "weapon" -> if (a.id == "wep_all") Integer.bitCount(geti(c, "wmask")) else { val i = wepIds.indexOf(a.id.removePrefix("wep_").removeSuffix("_100")); if (i >= 0) geti(c, "wk_$i") else 0 }
        "skins" -> SkinData.list.count { SkinStore.owned(c, it.id) }
        "daily" -> maxOf(geti(c, "dailyBest"), DailyStore.currentDay(c)).also { if (it > geti(c, "dailyBest")) p(c).edit().putInt("dailyBest", it).apply() }
        "special" -> when (a.id) {
            "sp_first_game" -> if (p(c).getBoolean("firstGame", false)) 1 else 0
            "sp_no_damage_10" -> geti(c, "nodmg")
            "sp_nuke_1", "sp_nuke_10", "sp_nuke_50" -> geti(c, "nukes")
            "sp_max_level_30", "sp_max_level_50" -> maxOf(1, geti(c, "bestLevel"))
            "sp_shop_buy_10" -> geti(c, "shop")
            "sp_ad_watch_25" -> geti(c, "ads")
            "sp_all_waves" -> AchData.list.count { it.id.startsWith("wave_") && claimed(c, it.id) }
            else -> 0  // sp_speed_wave / sp_combo_50: never set by the original either
        }
        "wave" -> c.getSharedPreferences("neon_rift", Context.MODE_PRIVATE).getInt("best_wave", 1)
        "kills" -> totalKills(c)
        "shards" -> MetaStore.totalEarned(c)
        "story" -> (1..200).count { StoryStore.stars(c, it) > 0 }
        "stars" -> (1..200).sumOf { StoryStore.stars(c, it) }
        else -> 0
    }

    private val COMPLETED = mapOf("ar" to "إنجاز مكتمل", "en" to "Completed", "de" to "Abgeschlossen", "id" to "Selesai", "es" to "Completado",
        "zh" to "已完成", "hi" to "पूरा", "tr" to "Tamamlandı", "ja" to "完了", "fr" to "Terminé", "pt" to "Completo", "ru" to "Завершено")

    /** achCheckAll(): every newly completed achievement is unlocked once in Play Games (PlayGames.unlockByGameId). Call after a run and when the list opens. */
    fun syncUnlocks(act: android.app.Activity) {
        for (a in AchData.list) {
            if (!done(act, a) || p(act).getBoolean("pg_${a.id}", false)) continue
            PlayGamesBridge.unlock(act, a.id)
            val lang = act.getSharedPreferences("neon_rift", Context.MODE_PRIVATE).getString("language", "ar") ?: "ar"
            // achShowCompletionToast: '🏆 ' + tr('ach_completed') + ': ' + tr(ach.nameKey)
            val msg = "🏆 " + (COMPLETED[lang] ?: COMPLETED["en"]!!) + ": " + AchData.t(lang, "ach_" + a.id + "_name")
            act.runOnUiThread {
                android.widget.Toast.makeText(act, msg, android.widget.Toast.LENGTH_SHORT).show()
                // vibrate([30,50,30,50,30]) in the original: one haptic tick, same setting as the dash-ready buzz
                if (SettingsStore.bool(act, "vibration")) act.window?.decorView?.performHapticFeedback(android.view.HapticFeedbackConstants.LONG_PRESS)
            }
            p(act).edit().putBoolean("pg_${a.id}", true).apply()
        }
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
