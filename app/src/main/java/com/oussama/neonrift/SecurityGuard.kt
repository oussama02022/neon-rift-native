package com.oussama.neonrift

import android.content.Context
import android.content.pm.PackageManager
import android.os.Build
import android.os.SystemClock
import android.util.Log
import java.security.MessageDigest
import java.security.SecureRandom
import javax.crypto.Mac
import javax.crypto.spec.SecretKeySpec

/**
 * Anti-tamper layer (port of js/core/security.js) for the native app's progress stores.
 *  1. HMAC-SHA256 signature over every protected prefs file (same secret as the original). Re-signed on every pause;
 *     verified once at start. SharedPreferences are written all over the app, so (unlike the JS storageSet hook) a
 *     crash between a write and the next pause leaves a stale signature. Therefore a mismatch is CORRECTED, never wiped
 *     (the original's audit() also "corrects only"): levels above their maximum are clamped, and the shard balance is
 *     capped at earned*1.1+2000 (the original migration ceiling), then everything is re-signed and flagged.
 *  2. Trusted clock for daily rewards: a device clock rolled back by 3 min..3 days is ignored (secTrustedNow).
 *  3. APK signing certificate check: set [EXPECTED_CERT_SHA256] to the release certificate's SHA-256 (hex) to enable;
 *     empty = skipped (debug builds are never checked).
 * Not ported: guardNumber (in-memory masking of state.shards) - shards live in SharedPreferences here, not a JS object.
 * NOTE: do not change [SECRET] after release or every player's signatures stop matching (data is then corrected once).
 */
object SecurityGuard {
    private const val TAG = "NeonSecurity"
    private val SECRET = listOf("nR!ft", "7Qx#v2", "Lm9\$kP", "zT4@wE", "b8&Yc1")  // SEC_SECRET, constant across versions
    private const val MAX_SHARDS = 99_999_999        // MAX_SHARDS
    private const val ROLLBACK_TOL = 3 * 60 * 1000L        // 3 minutes
    private const val ROLLBACK_MAX = 3 * 24 * 3600 * 1000L // more than 3 days = legitimate clock fix
    private const val SEC = "neon_sec"
    private const val MARK = "neon_sec_v1"
    private const val SALT = "neon_sec_salt"
    private const val TIME = "neon_sec_time"

    /** Release signing certificate SHA-256 (lower-case hex, no colons). Empty = signature check disabled. */
    const val EXPECTED_CERT_SHA256 = ""

    /** Progress stores (settings/controls/audio are intentionally unprotected, as in the original PROTECTED regex). */
    private val PROTECTED = listOf("neon_meta", "neon_ach", "neon_comps", "neon_relics", "neon_story", "neon_daily", "neon_challenge", "neon_storystate", "neon_adpacks", "neon_adhelper_v1")

    @Volatile var tampered = false; private set
    val reasons: MutableMap<String, Int> = HashMap()

    private fun flag(reason: String) { tampered = true; reasons[reason] = (reasons[reason] ?: 0) + 1; Log.w(TAG, "flag $reason") }

    // ---- key + signing ----
    private var keyBytes: ByteArray? = null
    private fun sec(c: Context) = c.getSharedPreferences(SEC, Context.MODE_PRIVATE)

    private fun key(c: Context): ByteArray {
        keyBytes?.let { return it }
        val p = sec(c)
        var salt = p.getString(SALT, null)
        if (salt == null || salt.length < 16) {
            val a = ByteArray(16); SecureRandom().nextBytes(a)
            salt = hex(a); p.edit().putString(SALT, salt).apply()
        }
        return MessageDigest.getInstance("SHA-256").digest((SECRET.joinToString("|") + "|" + salt).toByteArray()).also { keyBytes = it }
    }

    private fun hex(b: ByteArray) = b.joinToString("") { "%02x".format(it) }

    private fun hmac(c: Context, text: String): String {
        val m = Mac.getInstance("HmacSHA256")
        m.init(SecretKeySpec(key(c), "HmacSHA256"))
        return hex(m.doFinal(text.toByteArray())).substring(0, 40)  // 'h' + 40 hex chars as in sign()
    }

    /** Canonical text of a prefs file: sorted "key|type|value" lines. */
    private fun canonical(c: Context, file: String): String {
        val all = c.getSharedPreferences(file, Context.MODE_PRIVATE).all
        return all.entries.sortedBy { it.key }.joinToString("\n") { (k, v) -> "$k|${v?.javaClass?.simpleName}|$v" }
    }

    private fun sigOf(c: Context, file: String) = hmac(c, "$file\n" + canonical(c, file))

    private fun isEmpty(c: Context, file: String) = c.getSharedPreferences(file, Context.MODE_PRIVATE).all.isEmpty()

    /** Signs every protected store now. Call on every pause (NeonRiftApp does) and after a legitimate bulk change. */
    fun sign(c: Context) {
        try {
            val ed = sec(c).edit()
            for (f in PROTECTED) ed.putString("sig_$f", sigOf(c, f))
            ed.putString(MARK, "1").apply()
            persistTime(c)
        } catch (e: Throwable) { Log.w(TAG, "sign failed", e) }
    }

    /**
     * Call once at start (NeonRiftApp.onCreate). Fresh install / no marker yet (builds before the security layer):
     * sign what exists. Otherwise a store whose signature does not match is corrected and flagged.
     */
    fun onStart(c: Context) {
        try {
            checkApkSignature(c)
            checkEnvironment(c)
            val p = sec(c)
            if (p.getString(MARK, null) == null) { sign(c); initTime(c); return }
            for (f in PROTECTED) {
                if (isEmpty(c, f)) continue  // empty = fresh or about to be restored by SaveManager: nothing to verify
                if (p.getString("sig_$f", null) == sigOf(c, f)) continue
                flag("tamper:$f")
                correct(c, f)
            }
            audit(c)
            sign(c)  // re-sign the corrected state
            initTime(c)
        } catch (e: Throwable) { Log.w(TAG, "onStart failed", e) }
    }

    /** Correct (never wipe) a store whose signature did not match. */
    private fun correct(c: Context, file: String) {
        if (file == "neon_adhelper_v1") {  // ad-helper limits edited outside the app: lock today's offers and drop an armed boost
            c.getSharedPreferences(file, Context.MODE_PRIVATE).edit().putInt("count", AdHelperStore.DAILY_CAP).putBoolean("boostArmed", false).commit(); flag("adhelper"); return
        }
        if (file != "neon_meta") return
        val p = c.getSharedPreferences(file, Context.MODE_PRIVATE)
        val shards = p.getInt("shards", 0)
        val earned = p.getInt("earned", 0)
        if (earned > 0) {  // original migration ceiling: shards > earned*1.1 + 2000 is impossible
            val ceil = (earned * 1.1 + 2000).toInt()
            if (shards > ceil) { p.edit().putInt("shards", ceil).commit(); flag("shards:$file") }
        }
    }

    /** audit(): impossible values corrected without clearing progress. Safe to call any time (e.g. on resume). */
    fun audit(c: Context) {
        try {
            val p = c.getSharedPreferences("neon_meta", Context.MODE_PRIVATE)
            val ed = p.edit()
            var changed = false
            for (u in MetaData.upgrades) {
                val k = "up_${u.id}"
                if (!p.contains(k)) continue
                val lv = p.getInt(k, 0)
                val fixed = lv.coerceIn(0, u.max)
                if (fixed != lv) { ed.putInt(k, fixed); changed = true; flag("audit:meta:${u.id}") }
            }
            val sh = p.getInt("shards", 0)
            if (sh < 0 || sh > MAX_SHARDS) { ed.putInt("shards", sh.coerceIn(0, MAX_SHARDS)); changed = true; flag("audit:shards") }
            if (changed) ed.commit()
        } catch (e: Throwable) { Log.w(TAG, "audit failed", e) }
    }

    // ---- trusted clock (secTrustedNow) ----
    private var floorMs = 0L
    private var monoAtFloor = 0L
    private var timeReady = false

    private fun initTime(c: Context) {
        val p = sec(c)
        val real = System.currentTimeMillis()
        var last = p.getLong(TIME, 0L)
        if (p.getString("sig_time", null) != hmac(c, "$TIME\n$last")) last = 0L
        var floor = real
        if (last - real > ROLLBACK_TOL && last - real < ROLLBACK_MAX) { floor = last; flag("clock-rollback") }
        floorMs = floor; monoAtFloor = SystemClock.elapsedRealtime(); timeReady = true
    }

    /** Current time in ms that cannot be pushed back by rolling the device clock back (use for the daily reward). */
    fun trustedNow(c: Context): Long {
        if (!timeReady) initTime(c)
        val est = floorMs + (SystemClock.elapsedRealtime() - monoAtFloor)
        val real = System.currentTimeMillis()
        return if (real >= est - ROLLBACK_TOL) maxOf(real, est - ROLLBACK_TOL) else est
    }

    private fun persistTime(c: Context) {
        val v = trustedNow(c)
        sec(c).edit().putLong(TIME, v).putString("sig_time", hmac(c, "$TIME\n$v")).apply()
    }

    // ---- APK signature ----
    /** SHA-256 (hex) of the first signing certificate of this app, or null when unavailable. */
    @Suppress("DEPRECATION")
    fun certSha256(c: Context): String? = try {
        val sig = if (Build.VERSION.SDK_INT >= 28) {
            c.packageManager.getPackageInfo(c.packageName, PackageManager.GET_SIGNING_CERTIFICATES).signingInfo?.apkContentsSigners?.firstOrNull()
        } else c.packageManager.getPackageInfo(c.packageName, PackageManager.GET_SIGNATURES).signatures?.firstOrNull()
        sig?.let { hex(MessageDigest.getInstance("SHA-256").digest(it.toByteArray())) }
    } catch (e: Throwable) { null }

    private fun checkApkSignature(c: Context) {
        if (EXPECTED_CERT_SHA256.isEmpty() || BuildConfig.DEBUG) return
        val got = certSha256(c) ?: return
        // several fingerprints may be listed (Play app-signing key + upload key), comma separated; a re-signed (patched) APK matches none
        if (EXPECTED_CERT_SHA256.lowercase().split(',').map { it.trim().replace(":", "") }.none { it == got }) flag("apk-signature")
    }

    // ---- owner: soft detection of cheat tools. Nothing here blocks or punishes the player: a flag only stops this device from
    // uploading its save to the cloud (so a doctored save never overwrites a clean one) and shows a single notice for a doctored save.
    private val CHEAT_PACKAGES = listOf(
        "com.chelpus.lackypatch", "com.dimonvideo.luckypatcher", "com.forpda.lp", "com.android.vending.billing.InAppBillingService.LUCK",
        "com.android.vending.billing.InAppBillingService.COIN", "com.android.vending.billing.InAppBillingService.CLON",
        "catch_.me_.if_.you_.can_", "com.cih.game_cih", "com.freedom.android", "cc.madkite.freedom"
    )

    /** A cheat / patch tool is installed, a debugger is attached, or the process is being traced (ptrace: memory editors). */
    fun checkEnvironment(c: Context) {
        if (BuildConfig.DEBUG) return
        try {
            val pm = c.packageManager
            for (pkg in CHEAT_PACKAGES) {
                val found = try { pm.getPackageInfo(pkg, 0); true } catch (e: PackageManager.NameNotFoundException) { false }
                if (found) { flag("cheat-tool"); break }
            }
            if (android.os.Debug.isDebuggerConnected()) flag("debugger")
            val traced = try { java.io.File("/proc/self/status").readLines().firstOrNull { it.startsWith("TracerPid:") }?.substringAfter(':')?.trim()?.toIntOrNull() ?: 0 } catch (e: Throwable) { 0 }
            if (traced > 0) flag("ptrace")
        } catch (e: Throwable) { Log.w(TAG, "env check failed", e) }
    }

    /** True once anything suspicious was seen this run: callers use it only to withhold cloud uploads, never to hurt the player. */
    fun suspicious(): Boolean = tampered && reasons.keys.any { it == "apk-signature" || it == "cheat-tool" || it == "debugger" || it == "ptrace" || it.startsWith("tamper:") || it.startsWith("shards") }

    private var noticeShown = false
    /** One short notice (as the original's toast) when a doctored save was corrected. Quiet for everything else. */
    fun noticeIfNeeded(c: Context) {
        if (noticeShown || reasons.keys.none { it.startsWith("tamper:") }) return
        noticeShown = true
        try {
            val ar = java.util.Locale.getDefault().language == "ar"
            android.widget.Toast.makeText(c, if (ar) "تم اكتشاف تعديل في بيانات اللعبة وتمت استعادتها" else "Game data tampering detected - data restored", android.widget.Toast.LENGTH_LONG).show()
        } catch (e: Throwable) {}
    }
}
