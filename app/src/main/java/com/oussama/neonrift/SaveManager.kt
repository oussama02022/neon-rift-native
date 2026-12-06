package com.oussama.neonrift

import android.content.Context
import org.json.JSONArray
import org.json.JSONObject
import java.io.File

/**
 * D7 persistence guard: every progress store keeps its own SharedPreferences file ("neon_*"); this adds
 * a schema version, a rotating JSON backup in the app's private files dir and automatic restore when a
 * prefs file comes back empty/corrupt (the original game's storageGet fell back to defaults the same way).
 * Call [onStart] once in onCreate (before any store is read) and [backup] in onPause.
 */
object SaveManager {
    private const val SCHEMA = 1
    private val FILES = listOf("neon_rift", "neon_settings", "neon_meta", "neon_ach", "neon_comps", "neon_relics", "neon_story", "neon_daily", "neon_challenge", "neon_storystate", "neon_ngplus", "neon_runsave", "neon_story_loadout", "neon_adpacks", "neon_hudlayout")
    private fun dir(c: Context) = File(c.filesDir, "saves").apply { mkdirs() }
    private fun cur(c: Context) = File(dir(c), "backup.json")
    private fun prev(c: Context) = File(dir(c), "backup.prev.json")

    fun onStart(c: Context) {
        try {
            val empty = FILES.none { c.getSharedPreferences(it, Context.MODE_PRIVATE).all.isNotEmpty() }
            if (empty) restore(c, cur(c)) || restore(c, prev(c))
            migrate(c)
        } catch (_: Throwable) { }
    }

    /** Version hook: add steps here when a store's layout changes (never delete old keys). */
    private fun migrate(c: Context) {
        val meta = c.getSharedPreferences("neon_save", Context.MODE_PRIVATE)
        val v = meta.getInt("schema", 0)
        if (v < SCHEMA) meta.edit().putInt("schema", SCHEMA).apply()
    }

    fun backup(c: Context) {
        try {
            val root = JSONObject().put("schema", SCHEMA)
            val stores = JSONObject()
            for (f in FILES) {
                val o = JSONObject()
                for ((k, v) in c.getSharedPreferences(f, Context.MODE_PRIVATE).all) {
                    val e = JSONObject()
                    when (v) {
                        is Boolean -> e.put("t", "b").put("v", v)
                        is Int -> e.put("t", "i").put("v", v)
                        is Long -> e.put("t", "l").put("v", v)
                        is Float -> e.put("t", "f").put("v", v.toDouble())
                        is String -> e.put("t", "s").put("v", v)
                        is Set<*> -> e.put("t", "S").put("v", JSONArray(v.map { it.toString() }))
                        else -> continue
                    }
                    o.put(k, e)
                }
                stores.put(f, o)
            }
            root.put("stores", stores)
            val tmp = File(dir(c), "backup.tmp")
            tmp.writeText(root.toString())
            if (cur(c).exists()) cur(c).copyTo(prev(c), overwrite = true)
            tmp.renameTo(cur(c)).also { if (!it) { tmp.copyTo(cur(c), overwrite = true); tmp.delete() } }
        } catch (_: Throwable) { }
    }

    private fun restore(c: Context, f: File): Boolean {
        if (!f.exists()) return false
        return try {
            val stores = JSONObject(f.readText()).getJSONObject("stores")
            for (name in stores.keys()) {
                if (name !in FILES) continue
                val ed = c.getSharedPreferences(name, Context.MODE_PRIVATE).edit()
                val o = stores.getJSONObject(name)
                for (k in o.keys()) {
                    val e = o.getJSONObject(k)
                    when (e.getString("t")) {
                        "b" -> ed.putBoolean(k, e.getBoolean("v"))
                        "i" -> ed.putInt(k, e.getInt("v"))
                        "l" -> ed.putLong(k, e.getLong("v"))
                        "f" -> ed.putFloat(k, e.getDouble("v").toFloat())
                        "s" -> ed.putString(k, e.getString("v"))
                        "S" -> { val a = e.getJSONArray("v"); ed.putStringSet(k, (0 until a.length()).map { a.getString(it) }.toSet()) }
                    }
                }
                ed.apply()
            }
            true
        } catch (_: Throwable) { false }
    }
}
