package com.oussama.neonrift

import android.app.Activity
import android.content.Context
import android.util.Log
import com.google.android.gms.games.PlayGames
import com.google.android.gms.games.SnapshotsClient
import org.json.JSONObject

/**
 * Owner (publishing as an UPDATE of the original game): the original saved a Play Games "Saved Games" snapshot (slot neon_rift_save_v1, plain UTF-8 JSON, version 2 -
 * js/systems/playGames.js buildSnapshot + native/NeonSnapshotsPlugin.java). On an EMPTY native profile (new phone / cleared data) that snapshot is loaded after the Play Games
 * sign-in and turned into the same shape LegacyImport reads. It is never merged into a native profile that already has progress.
 * READ ONLY: the native game does NOT upload a snapshot yet, so the cloud keeps the original game's last save (see docs/OWNER_REVIEW_PLAN.md item 81).
 */
object CloudImport {
    private const val TAG = "NeonCloudImport"
    private const val SLOT = "neon_rift_save_v1"
    private const val SNAPSHOT_VERSION = 2

    fun startIfNeeded(act: Activity) {
        try {
            val f = act.getSharedPreferences("neon_legacy", Context.MODE_PRIVATE)
            // owner: with real native progress only the MISSING pieces are copied (story, best wave, achievements...); an empty profile gets the full restore
            val merge = LegacyImport.hasNativeProgress(act)
            val flag = if (merge) "cloud_rec1" else "cloud_done"
            if (f.getBoolean(flag, false)) return
            if (!f.getBoolean("done", false)) return                   // the local import goes first (it is the newer data); it calls us again when it found nothing
            if (!PlayGamesBridge.signedIn) return
            val client = PlayGames.getSnapshotsClient(act)
            client.open(SLOT, false, SnapshotsClient.RESOLUTION_POLICY_MOST_RECENTLY_MODIFIED)
                .addOnSuccessListener { result ->
                    try {
                        val snap = result.data ?: return@addOnSuccessListener      // conflict: try again next start
                        val bytes = snap.snapshotContents.readFully()
                        client.discardAndClose(snap)
                        if (bytes == null || bytes.isEmpty()) { f.edit().putBoolean(flag, true).apply(); return@addOnSuccessListener }
                        val s = JSONObject(String(bytes, Charsets.UTF_8))
                        if (s.optInt("v", 0) > SNAPSHOT_VERSION) return@addOnSuccessListener   // a newer game wrote it: never touch it
                        if (merge) {
                            val changed = LegacyImport.mergeMissing(act, toDump(s))
                            f.edit().putBoolean(flag, true).apply()
                            if (changed) act.recreate()
                        } else {
                            if (LegacyImport.hasNativeProgress(act)) { f.edit().putBoolean(flag, true).apply(); return@addOnSuccessListener }
                            if (LegacyImport.apply(act, toDump(s))) { f.edit().putBoolean(flag, true).apply(); act.recreate() }
                        }
                    } catch (e: Throwable) { Log.w(TAG, "cloud import failed", e) }
                }
                .addOnFailureListener { e -> Log.i(TAG, "no cloud save yet / unavailable: ${e.message}") }
        } catch (e: Throwable) { Log.w(TAG, "start failed", e) }
    }

    /** The snapshot (buildSnapshot) -> the localStorage-shaped keys that LegacyImport.apply reads. */
    internal fun toDump(s: JSONObject): Map<String, String> {
        val d = HashMap<String, String>()
        val meta = JSONObject()
        for (k in listOf("shards", "totalShardsEarned", "metaUpgrades", "currentSkin", "ownedSkins")) if (s.has(k)) meta.put(k, s.get(k))
        d["neon_meta_v1"] = meta.toString()
        if (s.has("maxWave")) d["neon_maxWave"] = s.opt("maxWave").toString()
        s.optJSONObject("relics")?.let { d["neon_relics_v1"] = it.toString() }
        s.optJSONObject("companions")?.let { d["neon_companions_v1"] = it.toString() }
        s.optJSONObject("achievements")?.let { d["neon_achievements_v1"] = it.toString() }
        val sp = s.optJSONObject("storyProgress")
        if (sp != null) {
            val st = JSONObject()
            if (sp.has("unlocked")) st.put("unlocked", sp.get("unlocked"))
            if (sp.has("stars")) st.put("stars", sp.get("stars"))
            if (s.has("storyPersistent")) st.put("persistent", s.get("storyPersistent"))
            if (s.has("storyNGPlus")) st.put("ngPlus", s.get("storyNGPlus"))
            if (s.has("storyNGPlusUnlocked")) st.put("ngPlusUnlocked", s.get("storyNGPlusUnlocked"))
            d["neon_story_v2"] = st.toString()
        }
        return d
    }
}
