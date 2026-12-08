package com.oussama.neonrift

import android.app.Activity
import android.util.Log
import com.google.android.gms.games.PlayGames
import com.google.android.gms.games.PlayGamesSdk

/**
 * Google Play Games Services (port of js/systems/playGames.js): silent sign-in at start, achievements,
 * the Highest Wave leaderboard and the built-in Play Games screens. Every call is fire-and-forget and
 * safe when Play Games is unavailable or the player is signed out (it just does nothing).
 */
object PlayGamesBridge {
    private const val TAG = "NeonPlayGames"
    private const val RC_ACHIEVEMENTS = 9003
    private const val RC_LEADERBOARD = 9004

    @Volatile var signedIn = false
        private set

    /** True once the SDK initialised without error (playGamesUI.js shows its corner buttons only when Play Games is available). */
    @Volatile var available = false
        private set

    /** Call once from MainActivity.onCreate: initialises the SDK and tries a silent sign-in. */
    fun init(activity: Activity) {
        try {
            PlayGamesSdk.initialize(activity.applicationContext)
            available = true
            PlayGames.getGamesSignInClient(activity).isAuthenticated.addOnCompleteListener { task ->
                signedIn = task.isSuccessful && task.result.isAuthenticated
                if (!signedIn) Log.i(TAG, "not signed in (silent)")
            }
        } catch (e: Throwable) {
            Log.w(TAG, "init failed", e)
        }
    }

    /** Explicit sign-in (e.g. from a settings button). */
    fun signIn(activity: Activity) {
        try {
            PlayGames.getGamesSignInClient(activity).signIn().addOnCompleteListener { task ->
                signedIn = task.isSuccessful && task.result.isAuthenticated
            }
        } catch (e: Throwable) {
            Log.w(TAG, "signIn failed", e)
        }
    }

    /** [key] is the original id such as "wave_10" or "kills_1000" (see [PlayGamesIds.achievements]). */
    fun unlock(activity: Activity, key: String) {
        val id = PlayGamesIds.achievements[key] ?: return
        if (!signedIn) return
        try { PlayGames.getAchievementsClient(activity).unlock(id) } catch (e: Throwable) { Log.w(TAG, "unlock $key failed", e) }
    }

    fun increment(activity: Activity, key: String, steps: Int) {
        val id = PlayGamesIds.achievements[key] ?: return
        if (!signedIn || steps <= 0) return
        try { PlayGames.getAchievementsClient(activity).increment(id, steps) } catch (e: Throwable) { Log.w(TAG, "increment $key failed", e) }
    }

    /** [key] is "highest_wave". */
    fun submitScore(activity: Activity, key: String, score: Long) {
        val id = PlayGamesIds.leaderboards[key] ?: return
        if (!signedIn || score <= 0) return
        try { PlayGames.getLeaderboardsClient(activity).submitScore(id, score) } catch (e: Throwable) { Log.w(TAG, "submitScore $key failed", e) }
    }

    @Suppress("DEPRECATION")
    fun showAchievements(activity: Activity) {
        if (!signedIn) { signIn(activity); return }
        try {
            PlayGames.getAchievementsClient(activity).achievementsIntent.addOnSuccessListener { activity.startActivityForResult(it, RC_ACHIEVEMENTS) }
        } catch (e: Throwable) { Log.w(TAG, "showAchievements failed", e) }
    }

    @Suppress("DEPRECATION")
    fun showLeaderboard(activity: Activity, key: String = "highest_wave") {
        val id = PlayGamesIds.leaderboards[key] ?: return
        if (!signedIn) { signIn(activity); return }
        try {
            PlayGames.getLeaderboardsClient(activity).getLeaderboardIntent(id).addOnSuccessListener { activity.startActivityForResult(it, RC_LEADERBOARD) }
        } catch (e: Throwable) { Log.w(TAG, "showLeaderboard failed", e) }
    }
}
