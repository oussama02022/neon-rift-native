package com.oussama.neonrift

import android.app.Activity
import android.content.Context
import android.os.Handler
import android.os.Looper
import android.webkit.WebResourceRequest
import android.webkit.WebResourceResponse
import android.webkit.WebView
import android.webkit.WebViewClient
import org.json.JSONArray
import org.json.JSONObject
import org.json.JSONTokener
import java.io.ByteArrayInputStream

/**
 * Owner (publishing as an UPDATE of the original game): the original app (Capacitor/WebView, same package) kept all progress in the WebView's localStorage.
 * That data stays inside the app's data folder after the update, so a hidden WebView opened on the same origin can read it back. This runs once, on a fresh native
 * profile only (never over native progress), converts the original JSON keys to the native stores and recreates the activity.
 * Imported: shards, total earned, upgrades, weapon upgrades, skins (+equipped), purchases already granted, best wave, relics, companions, claimed achievements, story progress, language.
 * Counters (achievement stats, daily reward, daily-challenge streak) are imported by importCounters. NOT imported: weapon evolutions (per-run in the original), controls/HUD layout, volumes.
 */
object LegacyImport {
    private const val FLAGS = "neon_legacy"
    private const val MAX_TRIES = 3
    private const val MAX_SHARDS = 99_999_999  // the original's shard cap (a balance above it was a test balance and is reset to 0)
    private const val TIMEOUT_MS = 8000L
    private val ORIGINS = listOf("https://localhost/", "http://localhost/")
    private const val JS = "(function(){try{var o={};for(var i=0;i<localStorage.length;i++){var k=localStorage.key(i);" +
        "if(k&&k.indexOf('neon')===0&&!/\\.(bak|corrupt)\$/.test(k))o[k]=localStorage.getItem(k);}return JSON.stringify(o);}catch(e){return 'ERR';}})()"

    private fun flags(c: Context) = c.getSharedPreferences(FLAGS, Context.MODE_PRIVATE)

    /** True when the native stores hold REAL progress (a played native profile or a restored backup): the import must never overwrite it.
     *  owner: a merely present key ("shards"=0 written by an empty first run) is NOT progress: it used to block the import for good. */
    fun hasNativeProgress(c: Context): Boolean {
        val m = c.getSharedPreferences("neon_meta", Context.MODE_PRIVATE).all
        for ((k, v) in m) {
            when {
                k == "shards" || k == "earned" -> if (((v as? Number)?.toInt() ?: 0) > 0) return true
                k.startsWith("up_") || k.startsWith("wu_") -> if (((v as? Number)?.toInt() ?: 0) > 0) return true
                k.startsWith("skin_") && k != "skin_equipped" -> if (v == true) return true
            }
        }
        if (c.getSharedPreferences("neon_rift", Context.MODE_PRIVATE).getInt("best_wave", 1) > 1) return true
        return nativeStoryUnlocked(c) > 1
    }

    internal fun nativeStoryUnlocked(c: Context): Int {
        val t = c.getSharedPreferences("neon_storystate", Context.MODE_PRIVATE).getString("text", null) ?: return 1
        return Regex("(?m)^unlocked=(\\d+)").find(t)?.groupValues?.get(1)?.toIntOrNull() ?: 1
    }

    /** owner: older builds could mark the import "done" while the profile was still empty (or imported only part of it): run the flow again once. */
    private fun migrateFlags(f: android.content.SharedPreferences) {
        if (f.getInt("ver", 0) >= 2) return
        f.edit().remove("done").remove("tries").remove("cloud_done").putInt("ver", 2).apply()
    }

    fun startIfNeeded(act: Activity) {
        try {
            val f = flags(act)
            migrateFlags(f)
            if (hasNativeProgress(act)) { f.edit().putBoolean("done", true).apply(); recoverIfNeeded(act); return }
            if (f.getBoolean("done", false) || f.getInt("tries", 0) >= MAX_TRIES) return
            f.edit().putInt("tries", f.getInt("tries", 0) + 1).apply()
            readDump(act, 0, false) { dump ->
                if (dump == null) return@readDump                       // load error / timeout: try again on the next start
                if (dump.isEmpty() || hasNativeProgress(act)) { f.edit().putBoolean("done", true).apply(); CloudImport.startIfNeeded(act); return@readDump }  // nothing local: try the Play Games cloud save
                val ok = try { apply(act, dump) } catch (_: Throwable) { false }
                if (ok) { f.edit().putBoolean("done", true).apply(); act.recreate() }
            }
        } catch (_: Throwable) { }
    }

    /** A native profile that already has progress but lacks pieces of the original one (story, best wave, achievements...): copy only what is missing, never lower anything. */
    private fun recoverIfNeeded(act: Activity) {
        try {
            val f = flags(act)
            if (f.getBoolean("rec1", false) || f.getInt("rtries", 0) >= MAX_TRIES) return
            f.edit().putInt("rtries", f.getInt("rtries", 0) + 1).apply()
            readDump(act, 0, false) { dump ->
                if (dump == null) return@readDump
                if (dump.isEmpty()) { f.edit().putBoolean("rec1", true).apply(); CloudImport.startIfNeeded(act); return@readDump }
                val changed = try { mergeMissing(act, dump) } catch (_: Throwable) { false }
                f.edit().putBoolean("rec1", true).apply()
                if (changed) act.recreate()
            }
        } catch (_: Throwable) { }
    }

    /** Adds what the native profile is missing from the original keys: higher best wave / story, claimed achievements, owned skins / relics / companions. Returns true when something changed. */
    internal fun mergeMissing(c: Context, d: Map<String, String>): Boolean {
        var ch = false
        d["neon_maxWave"]?.toDoubleOrNull()?.let { w ->
            val p = c.getSharedPreferences("neon_rift", Context.MODE_PRIVATE)
            if (w.isFinite() && w >= 1 && w.toInt() > p.getInt("best_wave", 1)) { p.edit().putInt("best_wave", w.toInt()).apply(); ch = true }
        }
        obj(d, "neon_story_v2")?.let { s ->
            val un = num(s, "unlocked")?.toInt() ?: 1
            if (un > nativeStoryUnlocked(c)) storyText(s)?.let { c.getSharedPreferences("neon_storystate", Context.MODE_PRIVATE).edit().putString("text", it).apply(); ch = true }
        }
        obj(d, "neon_achievements_v1")?.optJSONObject("claimed")?.let { cl ->
            val p = c.getSharedPreferences("neon_ach", Context.MODE_PRIVATE); val e = p.edit()
            for (k in cl.keys()) if (cl.optBoolean(k, false) && !p.getBoolean("claimed_$k", false)) { e.putBoolean("claimed_$k", true); ch = true }
            e.apply()
        }
        obj(d, "neon_meta_v1")?.let { m ->
            val p = c.getSharedPreferences("neon_meta", Context.MODE_PRIVATE); val e = p.edit()
            for (sk in strings(m.optJSONArray("ownedSkins"))) if (sk != "default" && !p.getBoolean("skin_$sk", false)) { e.putBoolean("skin_$sk", true); ch = true }
            e.apply()
        }
        obj(d, "neon_relics_v1")?.let { r ->
            val p = c.getSharedPreferences("neon_relics", Context.MODE_PRIVATE); val e = p.edit()
            for (id in strings(r.optJSONArray("unlocked"))) { val k = "own_${relicId(id)}"; if (!p.getBoolean(k, false)) { e.putBoolean(k, true); ch = true } }
            e.apply()
        }
        obj(d, "neon_companions_v1")?.let { cp ->
            val p = c.getSharedPreferences("neon_comps", Context.MODE_PRIVATE); val e = p.edit()
            for (id in strings(cp.optJSONArray("owned"))) { val k = "own_$id"; if (!p.getBoolean(k, false)) { e.putBoolean(k, true); ch = true } }
            e.apply()
        }
        if (importCounters(c, d)) ch = true
        return ch
    }

    /** Original counters that the native game also tracks: achievement stats, the daily reward state and the daily-challenge streak.
     *  Never lowers anything: counters take the larger value, and the daily states are copied only while the native one is still untouched. */
    internal fun importCounters(c: Context, d: Map<String, String>): Boolean {
        var ch = false
        val ach = obj(d, "neon_achievements_v1")
        val st = ach?.optJSONObject("stats")
        if (st != null) {
            val p = c.getSharedPreferences("neon_ach", Context.MODE_PRIVATE); val e = p.edit()
            fun big(key: String, v: Double?) { if (v != null && v.isFinite() && v > 0) { val n = minOf(v, 2_000_000_000.0).toInt(); if (n > p.getInt(key, 0)) { e.putInt(key, n); ch = true } } }
            big("kills", num(st, "totalKills")); big("boss", num(st, "totalBossKills")); big("nukes", num(st, "nukesFired"))
            big("nodmg", num(st, "noDamageWaves")); big("bestLevel", num(st, "bestLevel")); big("shop", num(st, "shopPurchases"))
            big("ads", num(st, "adsWatched")); big("dailyBest", num(st, "dailyBestStreak"))
            if (st.optBoolean("firstGameDone", false) && !p.getBoolean("firstGame", false)) { e.putBoolean("firstGame", true); ch = true }
            val wep = listOf("shotgun", "smg", "flame", "railgun", "cryo", "rocket", "disc", "chain", "swarm", "grenade", "sniper", "rift")  // native weapon order
            val wk = st.optJSONObject("weaponKills"); val wu = st.optJSONObject("weaponsUsed")
            var mask = p.getInt("wmask", 0)
            for ((i, w) in wep.withIndex()) {
                if (wk != null) big("wk_$i", num(wk, w))
                if (wu != null && wu.optBoolean(w, false) && (mask and (1 shl i)) == 0) { mask = mask or (1 shl i); ch = true }
            }
            e.putInt("wmask", mask); e.apply()
        }
        obj(d, "neon_daily_v1")?.let { dl ->  // daily reward: day, last claim time, streak, missed days waiting to be recovered
            val p = c.getSharedPreferences("neon_daily", Context.MODE_PRIVATE)
            val last = num(dl, "lastClaimTime")?.toLong() ?: 0L
            if (p.getLong("last", 0L) == 0L && last > 0L && last <= System.currentTimeMillis() + 86_400_000L) {
                val day = (num(dl, "currentDay")?.toInt() ?: 1).coerceIn(1, 28)
                val e = p.edit().putLong("last", last).putInt("day", day).putInt("streak", (num(dl, "streak")?.toInt() ?: 0).coerceIn(0, 10_000))
                val arr = dl.optJSONArray("pendingDays"); val out = JSONArray()
                if (arr != null) for (i in 0 until minOf(arr.length(), 7)) {
                    val o = arr.optJSONObject(i) ?: continue
                    val md = o.optInt("day", 0); if (md !in 1..28) continue
                    out.put(JSONObject().put("day", md).put("shards", DailyStore.reward(md)).put("big", o.optBoolean("isBig", false)))  // rewards are halved natively
                }
                e.putString("pending", out.toString()).apply(); ch = true
            }
        }
        obj(d, "neon_dailyChallenges_v1")?.optJSONObject("stats")?.let { sx ->  // daily-challenge streak (date "YYYY-MM-DD" -> yyyymmdd)
            val p = c.getSharedPreferences("neon_challenge", Context.MODE_PRIVATE)
            val best = num(sx, "bestStreak")?.toInt() ?: 0
            val e = p.edit()
            if (best > p.getInt("best_streak", 0)) { e.putInt("best_streak", best.coerceAtMost(10_000)); ch = true }
            val ds = sx.optString("lastCompletedDate", "")
            val m = Regex("^(\\d{4})-(\\d{2})-(\\d{2})$").find(ds)
            if (m != null && p.getInt("last_done_day", 0) == 0) {
                val key = m.groupValues[1].toInt() * 10000 + m.groupValues[2].toInt() * 100 + m.groupValues[3].toInt()
                e.putInt("last_done_day", key).putInt("streak", (num(sx, "currentStreak")?.toInt() ?: 0).coerceIn(0, 10_000)); ch = true
            }
            e.apply()
        }
        return ch
    }

    private fun readDump(act: Activity, i: Int, failed: Boolean, done: (Map<String, String>?) -> Unit) {
        if (i >= ORIGINS.size) { done(if (failed) null else emptyMap()); return }
        readOne(act, ORIGINS[i]) { m ->
            if (m != null && m.isNotEmpty()) done(m) else readDump(act, i + 1, failed || m == null, done)
        }
    }

    private fun readOne(act: Activity, origin: String, cb: (Map<String, String>?) -> Unit) {
        var finished = false
        var wv: WebView? = null
        fun finish(r: Map<String, String>?) {
            if (finished) return
            finished = true
            try { wv?.stopLoading(); wv?.destroy() } catch (_: Throwable) { }
            cb(r)
        }
        try {
            val w = WebView(act.applicationContext)
            wv = w
            w.settings.javaScriptEnabled = true
            w.settings.domStorageEnabled = true
            w.webViewClient = object : WebViewClient() {
                // never touch the network: answer every request on that origin with an empty page, the localStorage of the origin is what we want
                override fun shouldInterceptRequest(view: WebView, request: WebResourceRequest): WebResourceResponse =
                    WebResourceResponse("text/html", "utf-8", ByteArrayInputStream("<html><body></body></html>".toByteArray()))
                override fun onPageFinished(view: WebView, url: String?) {
                    view.evaluateJavascript(JS) { raw -> finish(parse(raw)) }
                }
            }
            w.loadUrl(origin)
            Handler(Looper.getMainLooper()).postDelayed({ finish(null) }, TIMEOUT_MS)
        } catch (_: Throwable) { finish(null) }
    }

    /** evaluateJavascript hands back a JSON string literal holding our JSON text. */
    internal fun parse(raw: String?): Map<String, String>? {
        if (raw == null) return null
        return try {
            val v = JSONTokener(raw).nextValue()
            if (v !is String || v == "ERR") return null
            val o = JSONObject(v)
            val out = HashMap<String, String>()
            for (k in o.keys()) out[k] = o.optString(k)
            out
        } catch (_: Throwable) { null }
    }

    private fun obj(d: Map<String, String>, k: String): JSONObject? = try { d[k]?.let { JSONObject(it) } } catch (_: Throwable) { null }
    private fun num(o: JSONObject, k: String): Double? {
        if (!o.has(k)) return null
        val v = o.opt(k)
        val d = when (v) { is Number -> v.toDouble(); is Boolean -> if (v) 1.0 else 0.0; is String -> v.toDoubleOrNull(); else -> null }
        return if (d != null && d.isFinite()) d else null
    }
    private fun strings(a: JSONArray?): List<String> = if (a == null) emptyList() else (0 until a.length()).mapNotNull { a.optString(it, "").takeIf { s -> s.isNotEmpty() } }
    private fun relicId(id: String) = if (id.startsWith("r_") && !id.startsWith("relic_")) "relic_" + id.removePrefix("r_") else id

    /** Converts the original localStorage keys into the native stores. Returns true when something was imported. */
    internal fun apply(c: Context, d: Map<String, String>): Boolean {
        var any = false

        // owner: the original sends its player UUID to the purchase-verify server (iap.js); keep the same id so the server still sees the same player
        d["neon_player_uuid_v1"]?.takeIf { it.length in 11..80 && it.all { ch -> ch.isLetterOrDigit() || ch == '-' || ch == '_' } }?.let { u ->
            val ip = c.getSharedPreferences("neon_iap", Context.MODE_PRIVATE)
            if (ip.getString("uuid", null).isNullOrEmpty()) ip.edit().putString("uuid", u).apply()
        }

        obj(d, "neon_meta_v1")?.let { m ->
            any = true
            val e = c.getSharedPreferences("neon_meta", Context.MODE_PRIVATE).edit()
            fun money(k: String): Int { val v = num(m, k) ?: 0.0; return if (v < 0 || v > MAX_SHARDS) 0 else v.toInt() }
            e.putInt("shards", money("shards")).putInt("earned", money("totalShardsEarned"))
            m.optJSONObject("metaUpgrades")?.let { mu ->
                for (k in mu.keys()) {
                    if (k == "weapons") {
                        val ws = mu.optJSONObject("weapons") ?: continue
                        for (w in ws.keys()) {
                            val ups = ws.optJSONObject(w) ?: continue
                            for (u in ups.keys()) { val l = num(ups, u)?.toInt() ?: continue; if (l > 0) e.putInt("wu_${w}_$u", l.coerceIn(0, WeaponData.MAX)) }
                        }
                    } else {
                        val l = num(mu, k)?.toInt() ?: continue
                        val max = MetaData.upgrades.firstOrNull { it.id == k }?.max ?: continue
                        if (l > 0) e.putInt("up_$k", l.coerceIn(0, max))
                    }
                }
            }
            val owned = strings(m.optJSONArray("ownedSkins"))
            for (s in owned) if (s != "default") e.putBoolean("skin_$s", true)
            val cur = m.optString("currentSkin", "default")
            if (cur == "default" || owned.contains(cur)) e.putString("skin_equipped", cur)
            val done = strings(m.optJSONArray("iapDone"))
            if (done.isNotEmpty()) e.putString("iap_done", done.takeLast(100).joinToString("\n"))
            e.apply()
        }

        d["neon_maxWave"]?.toDoubleOrNull()?.let { w ->
            if (w.isFinite() && w >= 1) { c.getSharedPreferences("neon_rift", Context.MODE_PRIVATE).edit().putInt("best_wave", w.toInt()).apply(); any = true }
        }
        d["neon_lang"]?.takeIf { it.length in 2..8 }?.let { l ->
            val p = c.getSharedPreferences("neon_rift", Context.MODE_PRIVATE)
            if (!p.contains("language")) p.edit().putString("language", l).apply()
        }

        obj(d, "neon_relics_v1")?.let { r ->
            any = true
            val e = c.getSharedPreferences("neon_relics", Context.MODE_PRIVATE).edit()
            for (id in strings(r.optJSONArray("unlocked"))) e.putBoolean("own_${relicId(id)}", true)
            r.optJSONObject("levels")?.let { lv -> for (k in lv.keys()) { val l = num(lv, k)?.toInt() ?: continue; e.putInt("lvl_${relicId(k)}", l.coerceIn(1, RelicStore.MAX_LEVEL)) } }
            val perm = strings(r.optJSONArray("permanent")).map { relicId(it) }
            val unlocked = strings(r.optJSONArray("unlocked")).map { relicId(it) }
            for (id in perm) if (unlocked.contains(id)) e.putBoolean("eq_$id", true)
            e.apply()
        }

        obj(d, "neon_companions_v1")?.let { cp ->
            any = true
            val e = c.getSharedPreferences("neon_comps", Context.MODE_PRIVATE).edit()
            val owned = strings(cp.optJSONArray("owned"))
            for (id in owned) e.putBoolean("own_$id", true)
            strings(cp.optJSONArray("equipped")).firstOrNull { owned.contains(it) }?.let { e.putString("active", it) }
            e.apply()
        }

        obj(d, "neon_achievements_v1")?.optJSONObject("claimed")?.let { cl ->
            val e = c.getSharedPreferences("neon_ach", Context.MODE_PRIVATE).edit()
            for (k in cl.keys()) if (cl.optBoolean(k, false)) { e.putBoolean("claimed_$k", true); any = true }
            e.apply()
        }

        obj(d, "neon_story_v2")?.let { s ->
            val text = storyText(s)
            if (text != null) { c.getSharedPreferences("neon_storystate", Context.MODE_PRIVATE).edit().putString("text", text).apply(); any = true }
        }
        if (importCounters(c, d)) any = true
        return any
    }

    /** The original neon_story_v2 JSON -> the native story text (GameState.h saveStory format). */
    internal fun storyText(s: JSONObject): String? {
        val sb = StringBuilder("neon_story_v2\n")
        num(s, "unlocked")?.let { sb.append("unlocked=").append(it.toInt().coerceAtLeast(1)).append('\n') }
        num(s, "ngPlus")?.let { sb.append("ngPlus=").append(it.toInt()).append('\n') }
        num(s, "ngPlusUnlocked")?.let { sb.append("ngPlusUnlocked=").append(it.toInt()).append('\n') }
        s.optJSONObject("stars")?.let { st -> for (k in st.keys()) { val n = num(st, k)?.toInt() ?: continue; if (k.toIntOrNull() != null && n >= 0) sb.append("star.").append(k).append('=').append(n.coerceAtMost(3)).append('\n') } }
        s.optJSONObject("persistent")?.let { p ->
            for (k in listOf("damageMul", "speedMul", "rateMul", "magnetMul", "maxHp", "level", "xp", "next", "multi", "crit", "critDmg", "bulletSize", "bulletSizeLevel", "thornsLevel", "powerDuration"))
                num(p, k)?.let { sb.append("p.").append(k).append('=').append(it).append('\n') }
            p.optJSONObject("nuke")?.let { n ->
                for (k in listOf("charge", "ready", "maxReady", "chargeRate", "radius", "damage", "nukeRateLvl", "nukeRadiusLvl", "nukeDamageLvl", "nukeChargesLvl", "unlocked"))
                    num(n, k)?.let { sb.append("p.nuke.").append(k).append('=').append(it).append('\n') }
            }
            p.optString("storyWeaponId", "").takeIf { it.isNotEmpty() && it != "null" }?.let { sb.append("p.storyWeaponId=").append(it).append('\n') }
            p.optJSONObject("perks")?.let { pk -> for (k in pk.keys()) num(pk, k)?.let { sb.append("perk.").append(k).append('=').append(it).append('\n') } }
        }
        return if (sb.length > 15) sb.toString() else null
    }
}
