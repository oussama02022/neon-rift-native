package com.oussama.neonrift

import android.app.Activity
import android.content.Context
import android.net.ConnectivityManager
import android.net.NetworkCapabilities
import android.os.Handler
import android.os.Looper
import android.util.Log
import android.view.Gravity
import android.view.ViewGroup
import android.widget.FrameLayout
import com.google.android.gms.ads.AdError
import com.google.android.gms.ads.AdListener
import com.google.android.gms.ads.AdRequest
import com.google.android.gms.ads.AdSize
import com.google.android.gms.ads.AdView
import com.google.android.gms.ads.FullScreenContentCallback
import com.google.android.gms.ads.LoadAdError
import com.google.android.gms.ads.MobileAds
import com.google.android.gms.ads.rewarded.RewardedAd
import com.google.android.gms.ads.rewarded.RewardedAdLoadCallback
import com.google.android.ump.ConsentRequestParameters
import com.google.android.ump.UserMessagingPlatform
import java.util.concurrent.atomic.AtomicBoolean

/**
 * AdMob (port of js/core/admob.js + js/ui/ads.js): UMP consent, bottom-center banner and the rewarded ad.
 *  - Real ad units of the original game in release builds; Google's official test units in debug builds
 *    (never click real ads while developing).
 *  - Rewarded: strictReward = true (the reward is granted only when AdMob reports it earned), 2 s cooldown,
 *    one retry on load failure, 120 s safety timeout.
 * All calls must happen on the main thread.
 */
object AdsBridge {
    private const val TAG = "NeonAds"
    private const val COOLDOWN_MS = 2000L
    private const val TIMEOUT_MS = 120_000L
    private const val RETRY_DELAY_MS = 1500L

    // js/core/admob.js ADMOB_CONFIG.units (public identifiers, shipped in every client)
    private const val REWARDED_UNIT = "ca-app-pub-9189273976407767/8634753588"
    private const val BANNER_UNIT = "ca-app-pub-9189273976407767/3582657326"
    // Google's documented sample units
    private const val TEST_REWARDED_UNIT = "ca-app-pub-3940256099942544/5224354917"
    private const val TEST_BANNER_UNIT = "ca-app-pub-3940256099942544/6300978111"

    private val handler = Handler(Looper.getMainLooper())
    private var initStarted = false
    @Volatile private var sdkReady = false
    private var lastShowAt = 0L
    private var banner: AdView? = null
    private var bannerWanted = false

    private fun rewardedUnit() = if (BuildConfig.DEBUG) TEST_REWARDED_UNIT else REWARDED_UNIT
    private fun bannerUnit() = if (BuildConfig.DEBUG) TEST_BANNER_UNIT else BANNER_UNIT

    /** Consent (UMP) first, then the Mobile Ads SDK; the banner is created 500 ms later like the original. */
    fun init(activity: Activity) {
        if (initStarted) return
        initStarted = true
        try {
            val info = UserMessagingPlatform.getConsentInformation(activity)
            info.requestConsentInfoUpdate(activity, ConsentRequestParameters.Builder().build(), {
                UserMessagingPlatform.loadAndShowConsentFormIfRequired(activity) { formError ->
                    if (formError != null) Log.w(TAG, "consent form: ${formError.message}")
                    if (info.canRequestAds()) startSdk(activity)
                }
            }, { err ->
                Log.w(TAG, "consent info failed (continuing): ${err.message}")
                startSdk(activity)
            })
            if (info.canRequestAds()) startSdk(activity)
        } catch (e: Throwable) {
            Log.w(TAG, "init failed", e)
        }
    }

    private var sdkStarting = false
    private fun startSdk(activity: Activity) {
        if (sdkReady || sdkStarting) return
        sdkStarting = true
        MobileAds.initialize(activity.applicationContext) {
            sdkReady = true  // admobIsReady(): true only after the SDK finished initializing (rewarded requests before that fail)
            Log.i(TAG, "Mobile Ads SDK ready")
            handler.postDelayed({ if (bannerWanted) showBanner(activity) }, 500)
        }
    }

    fun isReady() = sdkReady

    private fun online(ctx: Context): Boolean {
        val cm = ctx.getSystemService(Context.CONNECTIVITY_SERVICE) as? ConnectivityManager ?: return true
        val caps = cm.getNetworkCapabilities(cm.activeNetwork) ?: return false
        return caps.hasCapability(NetworkCapabilities.NET_CAPABILITY_INTERNET)
    }

    // ---------------------------------------------------------------- banner (menu only in the original)
    fun showBanner(activity: Activity) {
        bannerWanted = true
        if ((activity.getSystemService(Context.UI_MODE_SERVICE) as? android.app.UiModeManager)?.currentModeType == android.content.res.Configuration.UI_MODE_TYPE_TELEVISION) return  // admobShowBanner: no banners on TV (a remote cannot tap them)
        if (!sdkReady) return
        try {
            val existing = banner
            if (existing != null) { existing.visibility = android.view.View.VISIBLE; existing.resume(); return }
            val dm = activity.resources.displayMetrics
            val widthDp = (dm.widthPixels / dm.density).toInt()
            val view = AdView(activity).apply {
                setAdSize(AdSize.getCurrentOrientationAnchoredAdaptiveBannerAdSize(activity, widthDp))
                adUnitId = bannerUnit()
                adListener = object : AdListener() {
                    override fun onAdFailedToLoad(e: LoadAdError) { Log.w(TAG, "banner failed: ${e.message}") }
                }
            }
            activity.addContentView(view, FrameLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT, Gravity.BOTTOM or Gravity.CENTER_HORIZONTAL))
            view.loadAd(AdRequest.Builder().build())
            banner = view
        } catch (e: Throwable) { Log.w(TAG, "showBanner failed", e) }
    }

    fun hideBanner() {
        bannerWanted = false
        banner?.let { it.visibility = android.view.View.GONE; it.pause() }
    }

    fun pauseBanner() { try { banner?.pause() } catch (e: Throwable) {} }
    fun resumeBanner() { try { if (bannerWanted) banner?.resume() } catch (e: Throwable) {} }

    /** UMP privacy options (Google policy: EEA/UK users must be able to change their ad consent later). */
    fun privacyOptionsRequired(a: Activity): Boolean = try {
        UserMessagingPlatform.getConsentInformation(a).privacyOptionsRequirementStatus == com.google.android.ump.ConsentInformation.PrivacyOptionsRequirementStatus.REQUIRED
    } catch (e: Throwable) { false }
    fun showPrivacyOptions(a: Activity) {
        try { UserMessagingPlatform.showPrivacyOptionsForm(a) { err -> if (err != null) Log.w(TAG, "privacy form: ${err.message}") } } catch (e: Throwable) { Log.w(TAG, "privacy options failed", e) }
    }

    fun destroy() {
        banner?.let { (it.parent as? ViewGroup)?.removeView(it); it.destroy() }
        banner = null
    }

    // ---------------------------------------------------------------- rewarded
    /** [onDone] runs once on the main thread: (true, null) = reward earned; (false, reason) otherwise
     *  with reason in cooldown / offline / not_ready / load_failed / show_failed / timeout / closed. */
    private var showing = false
    private fun lang(c: Context): String? = c.getSharedPreferences("neon_rift", Context.MODE_PRIVATE).getString("language", "ar")

    /** ads.js showRewardAd: the same guards (offline, already showing, 2 s cooldown, SDK not ready) with the original's toast texts. */
    private fun toastFail(a: Activity, key: String, n: Int = 0) {
        val txt = AdsStrings.t(lang(a) ?: "en", key).replace("{n}", n.toString())
        android.widget.Toast.makeText(a, txt, android.widget.Toast.LENGTH_SHORT).show()
    }

    fun showRewarded(activity: Activity, onDone0: (Boolean, String?) -> Unit) {
        val onDone: (Boolean, String?) -> Unit = { ok, why ->
            showing = false
            if (ok) try { NativeAudio.sfx("coin") } catch (e: Throwable) {}
            if (!ok) when (why) {
                "load_failed" -> toastFail(activity, "adsErrorLoadFailed")
                "show_failed" -> toastFail(activity, "adsErrorShowFailed")
                "timeout" -> toastFail(activity, "adsErrorTimeout")
                "closed" -> toastFail(activity, "adsErrorNotCompleted")
            }
            onDone0(ok, why)
        }
        val now = System.currentTimeMillis()
        if (!online(activity)) { toastFail(activity, "adsNoInternet"); onDone0(false, "offline"); return }
        if (showing) { toastFail(activity, "adsShowing"); onDone0(false, "already_showing"); return }
        if (now - lastShowAt < COOLDOWN_MS) { toastFail(activity, "adsWaitSeconds", Math.ceil((COOLDOWN_MS - (now - lastShowAt)) / 1000.0).toInt()); onDone0(false, "cooldown"); return }
        if (!sdkReady) { toastFail(activity, "adsLoading"); onDone0(false, "not_ready"); return }
        showing = true
        lastShowAt = now
        val finished = AtomicBoolean(false)
        var earned = false
        val timeout = Runnable { if (finished.compareAndSet(false, true)) onDone(false, "timeout") }
        val longTimeout = Runnable { if (finished.compareAndSet(false, true)) onDone(false, "timeout") }  // 10 min safety once the ad is on screen
        fun finish(ok: Boolean, reason: String?) {
            if (!finished.compareAndSet(false, true)) return
            handler.removeCallbacks(timeout); handler.removeCallbacks(longTimeout)
            NativeAudio.hold(false)
            onDone(ok, reason)
        }
        handler.postDelayed(timeout, TIMEOUT_MS)

        fun load(attempt: Int) {
            RewardedAd.load(activity, rewardedUnit(), AdRequest.Builder().build(), object : RewardedAdLoadCallback() {
                override fun onAdLoaded(ad: RewardedAd) {
                    if (finished.get()) return
                    ad.fullScreenContentCallback = object : FullScreenContentCallback() {
                        override fun onAdShowedFullScreenContent() {
                            NativeAudio.hold(true)
                            handler.removeCallbacks(timeout); handler.postDelayed(longTimeout, 600_000L)  // the 120 s load timeout no longer applies once shown
                        }
                        override fun onAdDismissedFullScreenContent() {
                            // the reward event can land a moment after the close event: wait 1.8 s before judging "not completed" (admob.js grace)
                            val judge = { if (earned) AchStore.adWatched(activity); finish(earned, if (earned) null else "closed") }
                            if (earned) judge() else handler.postDelayed({ judge() }, 1800)
                        }
                        override fun onAdFailedToShowFullScreenContent(e: AdError) { finish(false, "show_failed") }
                    }
                    ad.show(activity) { earned = true }
                }
                override fun onAdFailedToLoad(e: LoadAdError) {
                    Log.w(TAG, "rewarded load failed (attempt $attempt): ${e.message}")
                    if (attempt == 0 && !finished.get()) handler.postDelayed({ load(1) }, RETRY_DELAY_MS) else finish(false, "load_failed")
                }
            })
        }
        load(0)
    }
}
