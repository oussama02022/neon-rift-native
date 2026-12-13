package com.oussama.neonrift

import android.app.Activity
import android.content.Context
import android.util.Log
import com.google.android.gms.games.PlayGames
import com.google.android.gms.games.SnapshotsClient
import com.google.android.gms.games.snapshot.SnapshotMetadataChange
import org.json.JSONArray
import org.json.JSONObject

/**
 * Owner (update of the original game): uploads the Play Games "Saved Games" snapshot (slot neon_rift_save_v1, JSON v2 - the original's format) so a player who changes phone
 * gets the CURRENT progress, and the cloud stays readable by the original-format loader (CloudImport).
 * Safety: read-modify-write inside ONE open snapshot; the cloud JSON is the BASE (so every field the native game does not know - daily, evolutions, stats, layout - is kept untouched),
 * and only values the native game owns are merged in with "never lose" rules (max / union), as playGames.js _mergeSnapshot does. Nothing is uploaded when the native profile has no progress,
 * when the cloud holds a newer-format snapshot, in debug builds (test grants), or more than once per 2 minutes.
 */
object CloudSave {
    private const val TAG = "NeonCloudSave"
    private const val SLOT = "neon_rift_save_v1"
    private const val SNAPSHOT_VERSION = 2
    private const val MAX_SHARDS = 99_999_999
    private const val MIN_GAP_MS = 120_000L
    private const val MAX_BYTES = 2_900_000

    fun syncIfDue(act: Activity) {
        try {
            if (BuildConfig.DEBUG || !PlayGamesBridge.signedIn || SecurityGuard.suspicious()) return
            val f = act.getSharedPreferences("neon_legacy", Context.MODE_PRIVATE)
            if (!f.getBoolean("done", false) || !LegacyImport.hasNativeProgress(act)) return   // imports first; never upload an empty profile
            val now = System.currentTimeMillis()
            if (now - f.getLong("cloud_saved_at", 0L) < MIN_GAP_MS) return
            f.edit().putLong("cloud_saved_at", now).apply()
            val client = PlayGames.getSnapshotsClient(act)
            client.open(SLOT, true, SnapshotsClient.RESOLUTION_POLICY_MOST_RECENTLY_MODIFIED)
                .addOnSuccessListener { result ->
                    try {
                        val snap = result.data ?: return@addOnSuccessListener
                        val bytes = snap.snapshotContents.readFully()
                        val cloud = if (bytes == null || bytes.isEmpty()) JSONObject() else JSONObject(String(bytes, Charsets.UTF_8))
                        if (cloud.optInt("v", SNAPSHOT_VERSION) > SNAPSHOT_VERSION) { client.discardAndClose(snap); return@addOnSuccessListener }
                        val merged = merge(act, cloud)
                        val out = merged.toString().toByteArray(Charsets.UTF_8)
                        if (out.size < 2 || out.size > MAX_BYTES || !sane(merged)) { client.discardAndClose(snap); return@addOnSuccessListener }
                        snap.snapshotContents.writeBytes(out)
                        client.commitAndClose(snap, SnapshotMetadataChange.Builder().setDescription("Neon Rift Save").build())
                            .addOnFailureListener { e -> Log.w(TAG, "commit failed: ${e.message}") }
                    } catch (e: Throwable) { Log.w(TAG, "sync failed", e) }
                }
                .addOnFailureListener { e -> Log.i(TAG, "open failed: ${e.message}") }
        } catch (e: Throwable) { Log.w(TAG, "start failed", e) }
    }

    private fun sane(s: JSONObject): Boolean {
        val sh = s.optDouble("shards", -1.0); val tot = s.optDouble("totalShardsEarned", -1.0)
        return sh in 0.0..MAX_SHARDS.toDouble() && tot in 0.0..MAX_SHARDS.toDouble()
    }

    private fun arr(a: JSONArray?): MutableList<String> = if (a == null) mutableListOf() else (0 until a.length()).mapNotNull { a.optString(it, "").takeIf { s -> s.isNotEmpty() } }.toMutableList()

    /** cloud (base) + the native stores -> the snapshot to upload. */
    internal fun merge(c: Context, cloud: JSONObject): JSONObject {
        val m = JSONObject(cloud.toString())
        val meta = c.getSharedPreferences("neon_meta", Context.MODE_PRIVATE)
        m.put("v", SNAPSHOT_VERSION).put("ts", System.currentTimeMillis())

        // shards: the snapshot that EARNED more wins (so shards spent on another device are not re-granted), equal earnings -> the smaller balance
        val lTot = meta.getInt("earned", 0); val lSh = meta.getInt("shards", 0)
        val cTot = cloud.optDouble("totalShardsEarned", 0.0).let { if (it.isFinite() && it >= 0) it.toInt() else 0 }
        val cSh = cloud.optDouble("shards", lSh.toDouble()).let { if (it.isFinite() && it >= 0) it.toInt() else lSh }
        m.put("totalShardsEarned", maxOf(lTot, cTot))
        m.put("shards", if (lTot == cTot) minOf(lSh, cSh) else if (cTot > lTot) cSh else lSh)

        // upgrades: max per id, weapon upgrades max per key
        val mu = m.optJSONObject("metaUpgrades") ?: JSONObject().also { m.put("metaUpgrades", it) }
        for (u in MetaData.upgrades) { val l = meta.getInt("up_${u.id}", 0); if (l > 0) mu.put(u.id, maxOf(l, mu.optInt(u.id, 0))) }
        val wu = mu.optJSONObject("weapons") ?: JSONObject().also { mu.put("weapons", it) }
        for ((k, v) in meta.all) {
            if (!k.startsWith("wu_") || v !is Int || v <= 0) continue
            val rest = k.removePrefix("wu_"); val i = rest.indexOf('_'); if (i <= 0) continue
            val w = rest.substring(0, i); val key = rest.substring(i + 1)
            val one = wu.optJSONObject(w) ?: JSONObject().also { wu.put(w, it) }
            one.put(key, maxOf(v, one.optInt(key, 0)))
        }

        // skins
        val skins = arr(m.optJSONArray("ownedSkins")); if (!skins.contains("default")) skins.add("default")
        for (s in SkinData.list) if (s.id != "default" && meta.getBoolean("skin_${s.id}", false) && !skins.contains(s.id)) skins.add(s.id)
        m.put("ownedSkins", JSONArray(skins))
        meta.getString("skin_equipped", null)?.let { if (skins.contains(it)) m.put("currentSkin", it) }

        // best wave
        val bw = c.getSharedPreferences("neon_rift", Context.MODE_PRIVATE).getInt("best_wave", 1)
        m.put("maxWave", maxOf(bw, m.optInt("maxWave", 1)))

        // story: unlocked level and stars (max), from the native story text
        c.getSharedPreferences("neon_storystate", Context.MODE_PRIVATE).getString("text", null)?.let { t ->
            val sp = m.optJSONObject("storyProgress") ?: JSONObject().put("unlocked", 1).put("stars", JSONObject()).also { m.put("storyProgress", it) }
            val stars = sp.optJSONObject("stars") ?: JSONObject().also { sp.put("stars", it) }
            for (line in t.lineSequence()) {
                val e = line.indexOf('='); if (e <= 0) continue
                val k = line.substring(0, e); val v = line.substring(e + 1).toDoubleOrNull()?.toInt() ?: continue
                if (k == "unlocked") sp.put("unlocked", maxOf(v, sp.optInt("unlocked", 1)))
                else if (k.startsWith("star.")) { val lv = k.removePrefix("star."); stars.put(lv, maxOf(v.coerceIn(0, 3), stars.optInt(lv, 0))) }
            }
        }

        // relics: ownership and levels never decrease; the 3 equipped slots follow the native choice
        val rp = c.getSharedPreferences("neon_relics", Context.MODE_PRIVATE)
        val rel = m.optJSONObject("relics") ?: JSONObject().also { m.put("relics", it) }
        val unlocked = arr(rel.optJSONArray("unlocked"))
        val levels = rel.optJSONObject("levels") ?: JSONObject().also { rel.put("levels", it) }
        val perm = ArrayList<Any?>()
        for (r in RelicData.list) {
            if (RelicStore.owned(c, r.id) && !unlocked.contains(r.id)) unlocked.add(r.id)
            val l = RelicStore.level(c, r.id); if (l > 1) levels.put(r.id, maxOf(l, levels.optInt(r.id, 1)))
            if (RelicStore.equipped(c, r.id) && perm.size < 3) perm.add(r.id)
        }
        rel.put("unlocked", JSONArray(unlocked))
        if (rp.all.isNotEmpty()) { while (perm.size < 3) perm.add(JSONObject.NULL); rel.put("permanent", JSONArray(perm)) }

        // companions
        val cp = c.getSharedPreferences("neon_comps", Context.MODE_PRIVATE)
        val comp = m.optJSONObject("companions") ?: JSONObject().also { m.put("companions", it) }
        val owned = arr(comp.optJSONArray("owned"))
        for (k in CompData.list) if (cp.getBoolean("own_${k.id}", false) && !owned.contains(k.id)) owned.add(k.id)
        comp.put("owned", JSONArray(owned))
        val active = cp.getString("active", "") ?: ""
        if (active.isNotEmpty() && owned.contains(active)) comp.put("equipped", JSONArray(listOf(active)))

        // achievements: claimed rewards only (never un-claim)
        val ap = c.getSharedPreferences("neon_ach", Context.MODE_PRIVATE)
        val ach = m.optJSONObject("achievements") ?: JSONObject().also { m.put("achievements", it) }
        val claimed = ach.optJSONObject("claimed") ?: JSONObject().also { ach.put("claimed", it) }
        for ((k, v) in ap.all) if (k.startsWith("claimed_") && v == true) claimed.put(k.removePrefix("claimed_"), true)
        return m
    }
}
