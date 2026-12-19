package com.oussama.neonrift

import android.app.Activity
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.graphics.Color
import android.graphics.Typeface
import android.graphics.drawable.GradientDrawable
import android.view.Gravity
import android.view.MotionEvent
import android.view.View
import android.view.ViewGroup
import android.widget.Button
import android.widget.FrameLayout
import android.widget.LinearLayout
import android.widget.ProgressBar
import android.widget.ScrollView
import android.widget.TextView

class MainActivity : Activity() {
    private var gameView: NativeGameView? = null
    private val handler = Handler(Looper.getMainLooper())
    private val prefs by lazy { getSharedPreferences("neon_rift", MODE_PRIVATE) }
    private var selectedLanguage = "ar"
    private val cyan = Color.rgb(82, 247, 255)
    private val purple = Color.rgb(167, 139, 250)
    private val background = Color.BLACK

    private data class Language(val code: String, val name: String, val flag: String)
    private val languages = listOf(
        Language("ar", "العربية", "🇩🇿"), Language("en", "English", "🇬🇧"),
        Language("es", "Español", "🇪🇸"), Language("zh", "中文", "🇨🇳"),
        Language("ja", "日本語", "🇯🇵"), Language("fr", "Français", "🇫🇷"),
        Language("pt", "Português", "🇵🇹"), Language("ru", "Русский", "🇷🇺"),
        Language("de", "Deutsch", "🇩🇪"), Language("id", "Indonesia", "🇮🇩"),
        Language("hi", "हिन्दी", "🇮🇳"), Language("tr", "Türkçe", "🇹🇷")
    )

    @Suppress("DEPRECATION")
    private fun applyImmersiveMode() {
        window.decorView.systemUiVisibility = (
            View.SYSTEM_UI_FLAG_FULLSCREEN or View.SYSTEM_UI_FLAG_HIDE_NAVIGATION or
                View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY or View.SYSTEM_UI_FLAG_LAYOUT_STABLE or
                View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN or View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
            )
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        SaveManager.onStart(this)  // D7: restore from backup if the stores are empty (before anything reads them)
        LegacyImport.startIfNeeded(this)  // owner: update over the original (WebView) game -> import its localStorage progress once, on an empty native profile
        // TEST GRANT (owner request 2026-12-08, debug builds only, once): 9,999,999 shards to try every new ship skin. Remove before release.
        if (BuildConfig.DEBUG) try { val tp = getSharedPreferences("neon_testgrant", MODE_PRIVATE); if (!tp.getBoolean("ships_v1", false)) { MetaStore.addShards(this, 9_999_999 - MetaStore.shards(this)); tp.edit().putBoolean("ships_v1", true).apply() } } catch (e: Throwable) {}
        applyImmersiveMode()
        PlayGamesBridge.init(this)
        AdsBridge.init(this)
        window.addFlags(android.view.WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        selectedLanguage = prefs.getString("language", "ar") ?: "ar"
        // Music now waits for the loading screen to finish (it has its own rift sounds); showLoading() starts the menu track afterwards.
        try { audio = GameAudio(this).also { it.applySettings(); it.onInterrupt = { handler.post { autoPauseNow("autoPauseAudio") } } } } catch (e: Exception) { android.util.Log.w("NeonRift", "audio init failed", e) }
        showLoading()
    }

    private fun dp(value: Int): Int = (value * resources.displayMetrics.density).toInt()

    private fun panelBackground(stroke: Int = Color.rgb(21, 33, 47), fill: Int = Color.rgb(6, 9, 16)): GradientDrawable =
        GradientDrawable().apply {
            shape = GradientDrawable.RECTANGLE
            cornerRadius = dp(16).toFloat()
            setColor(fill)
            setStroke(dp(1), stroke)
        }

    private fun text(value: String, size: Float, color: Int, bold: Boolean = false): TextView =
        TextView(this).apply {
            text = value
            textSize = size
            setTextColor(color)
            gravity = Gravity.CENTER
            if (bold) typeface = Typeface.create("sans-serif-black", Typeface.BOLD)
        }

    private fun baseScreen(): LinearLayout {
        return LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            gravity = Gravity.CENTER
            setPadding(dp(24), dp(24), dp(24), dp(24))
            setBackgroundColor(this@MainActivity.background)
            layoutParams = FrameLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT
            )
        }
    }

    private fun addBrand(parent: LinearLayout, small: Boolean = false) {
        val brand = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            gravity = Gravity.CENTER
        }
        brand.addView(text("◉", if (small) 48f else 64f, cyan, true))
        val title = LinearLayout(this).apply { orientation = LinearLayout.HORIZONTAL; gravity = Gravity.CENTER }
        title.addView(text("NEON", if (small) 30f else 38f, cyan, true))
        title.addView(text(" RIFT", if (small) 30f else 38f, purple, true))
        brand.addView(title)
        brand.addView(text("A R E N A   R O G U E L I T E", 10f, Color.LTGRAY, true))
        parent.addView(brand)
    }

    private fun showLoading() {
        // Native recreation of the original loading composition (index.html + main-ui.css + loading.js).
        val loading = NativeLoadingView(this)
        loading.language = selectedLanguage
        setContentView(loading)
        UiSound.sfxName("rift_charge")  // the loading screen's own sound; the game music starts only after it

        // Original main.js runStep sequence: each step sets the target, waits 55 ms, runs, waits 35 ms; hide() = 100 then 550 ms.
        val targets = intArrayOf(5, 12, 18, 28, 40, 45, 52, 58, 65, 75, 84, 92, 95, 97)
        var i = 0
        lateinit var step: Runnable
        step = Runnable {
            if (i < targets.size) {
                // FINISH_PLAN: real warm-up work per step (data tables, saved stats, shared art sheet) instead of an empty delay
                try {
                    when (i) {
                        2 -> { WeaponData.list.size; SkinData.list.size; RelicData.list.size }
                        4 -> MetaStore.shards(this)
                        6 -> InfoStats.hashCode()
                        8 -> ArtSheet.get(this)
                    }
                } catch (e: Throwable) { }
                loading.setProgress(targets[i++]); handler.postDelayed(step, 90)
            }
            else {
                loading.setProgress(100)
                handler.postDelayed({
                    audio?.music("menu_a")
                    if (prefs.getBoolean("language_chosen", false)) showMainMenu()
                    else showLanguageSelection()
                }, 900)
            }
        }
        handler.post(step)
    }

    private fun showLanguageSelection(fromSettings: Boolean = false) {
        screen = "language"
        // Native recreation of #languageSelectPanel (NativeLanguageView).
        setContentView(NativeLanguageView(this, selectedLanguage) { code ->
            selectedLanguage = code
            prefs.edit().putString("language", code).putBoolean("language_chosen", true).apply()
            if (fromSettings) showSettings() else showMainMenu()
        })
    }

    private fun showMainMenu() {
        exitConfirm = null
        if (screen != "menu" && screen != "loading" && screen != "language") UiSound.close()
        screen = "menu"
        // Native recreation of the original #menu (NativeMenuView).
        val ar = selectedLanguage == "ar"
        setContentView(NativeMenuView(this, selectedLanguage, prefs.getInt("best_wave", 1), MetaStore.shards(this)) { action ->
            if (action != NativeMenuView.Action.ENDLESS && action != NativeMenuView.Action.CONTINUE && action != NativeMenuView.Action.EXIT) UiSound.open()  // menu.js: menu_open on every panel
            when (action) {
                NativeMenuView.Action.CONTINUE -> startGame(resume = true)  // menu.js #continueBtn -> loadGame()
                NativeMenuView.Action.ENDLESS -> startGame()  // "start" is always a new run; the old save is overwritten at the first wave start, as in the original
                NativeMenuView.Action.SETTINGS -> showSettings()
                NativeMenuView.Action.SHOP -> showShop()
                NativeMenuView.Action.STORY -> if (NgPlus.current(this) > 0 || NgPlus.unlocked(this) > 0) { screen = "ngplus"; setContentView(NgPlusView(this, selectedLanguage, { showMainMenu() }, { showStory() })) } else showStory()
                NativeMenuView.Action.DAILY_CHALLENGES -> { screen = "challenge"; setContentView(NativeChallengeView(this, selectedLanguage, { item -> startGame(challenge = item) }, { showMainMenu() })) }
                NativeMenuView.Action.INFO -> { screen = "info"; setContentView(NativeInfoView(this, selectedLanguage) { showMainMenu() }) }
                NativeMenuView.Action.REWARDS -> { screen = "daily"; setContentView(NativeDailyView(this, selectedLanguage) { showMainMenu() }) }
                NativeMenuView.Action.ACHIEVEMENTS -> { screen = "ach"; setContentView(NativeAchievementsView(this, selectedLanguage) { showMainMenu() }) }
                NativeMenuView.Action.DIFFICULTY -> {
                    val order = listOf("normal", "hard", "nightmare")
                    val cur = SettingsStore.str(this, "difficulty")
                    SettingsStore.setStr(this, "difficulty", order[(order.indexOf(cur) + 1) % order.size])
                    showMainMenu()
                }
                NativeMenuView.Action.EXIT -> showExitConfirm()
                else -> android.widget.Toast.makeText(this, CommonStrings.soon(selectedLanguage), android.widget.Toast.LENGTH_SHORT).show()
            }
        })
        // original #pgCorner: Play Games achievements + leaderboard buttons, top-right of the menu
        addContentView(PgCornerView(this, { PlayGamesBridge.showAchievements(this) }, { PlayGamesBridge.showLeaderboard(this) }),
            FrameLayout.LayoutParams(-2, -2, Gravity.TOP or Gravity.END).apply { topMargin = dp(10); rightMargin = dp(12) })
        // original #adhCorner (menu-corner-left): Ad Helper button, shown only when a rewarded ad can be requested
        var adhPanel: View? = null
        addContentView(AdHelperCornerView(this) {
            if (adhPanel != null) return@AdHelperCornerView
            val panel = AdHelperPanel(this, selectedLanguage) { adhPanel?.let { (it.parent as? ViewGroup)?.removeView(it) }; adhPanel = null }
            adhPanel = panel
            addContentView(panel, FrameLayout.LayoutParams(-1, -1))
        }, FrameLayout.LayoutParams(-2, -2, Gravity.TOP or Gravity.START).apply { topMargin = dp(10); leftMargin = dp(12) })
    }

    /** story.js storyStartLevel: the loadout screen opens before every story level (start, retry, next). */
    private fun showLoadout(lvl: Int) {
        screen = "loadout"
        setContentView(StoryLoadoutView(this, selectedLanguage, lvl, { startGame(lvl) }, { showStory() }))
    }

    private fun showStory() {
        screen = "story"
        setContentView(NativeStoryView(this, selectedLanguage, { lvl -> showLoadout(lvl) }, { showMainMenu() }))
    }

    private fun showShop() {
        screen = "shop"
        setContentView(NativeShopView(this, selectedLanguage) { showMainMenu() })
    }

    private fun showSettings() {
        screen = "settings"
        if (audio == null) audio = GameAudio(this).also { it.onInterrupt = { handler.post { autoPauseNow("autoPauseAudio") } } }
        setContentView(NativeSettingsView(this, selectedLanguage, { audio?.applySettings() },
            onLanguage = { showLanguageSelection(fromSettings = true) }, onClose = { showMainMenu() }))
    }

    // admob.js admobEnforceBanner: the banner is visible only while the main menu is shown
    private var screen = "loading"
        set(v) { field = v; if (v == "menu") AdsBridge.showBanner(this) else AdsBridge.hideBanner() }
    private var root: FrameLayout? = null
    private var hudText: TextView? = null
    private var weaponButton: WeaponSwitchView? = null
    private var fireButton: TextView? = null
    private var hudView: InGameHudView? = null
    private var bannerView: BannerView? = null
    private var lastWaveEvent = -1
    private var lastEventsCleared = 0
    private var lastExtraBanner = 0
    private var lastWaveShown = 0
    private var lastStoryShown = 0
    private var lastDashCd = 0f
    private var lastSaveSeq = -1
    private var runPrevBest = 0  // best wave before this run (runSummary RS.prevBest)
    private var boostActive = false; private var boostCarry = 0.0
    private var shardsPaidWhole = -1  // whole shards of this run already added to the balance (-1: not yet synced with the native run)
    /** Shards are paid LIVE as the run earns them (original: metaAddShards adds to the saved balance at each kill/wave/coin), so leaving a run keeps them. */
    private fun payRunShards() {
        val whole = Math.floor(NativePlatform.nativeRunShards().toDouble()).toInt()
        if (shardsPaidWhole < 0) { shardsPaidWhole = whole; return }  // a continued run restores shards that were already paid
        if (whole > shardsPaidWhole) {
            val delta = whole - shardsPaidWhole
            var pay = delta
            if (boostActive) { boostCarry += delta * (AdHelperStore.BOOST_MULT - 1.0); val extra = boostCarry.toInt(); boostCarry -= extra; pay += extra }  // adHelper boost: ×1.5 run shards
            MetaStore.addShards(this, pay); shardsPaidWhole = whole
        }
    }
    private val weIds = arrayOf("rush", "elite", "horde", "surround", "bounty", "supply")
    private val weColors = intArrayOf(0xFF52F7FF.toInt(), 0xFFFFD166.toInt(), 0xFFFF7A59.toInt(), 0xFFFF4D6D.toInt(), 0xFFFFE066.toInt(), 0xFF7DFFB0.toInt())
    private val weIcons = arrayOf("⚡", "👑", "🌊", "🎯", "💰", "📦")
    private var audio: GameAudio? = null
    private var dashButton: DashButtonView? = null
    private var hudButtons: HudButtonsView? = null
    private var buttonsAlpha = 1f
    /** input.js inputApplyButtonsOpacity: settings "buttonsOpacity" (20..100) on the HUD, the touch buttons and the boss/wave messages. */
    private fun applyButtonsOpacity() {
        buttonsAlpha = (SettingsStore.int(this, "buttonsOpacity").coerceIn(20, 100)) / 100f
        hudText?.alpha = buttonsAlpha; hudView?.alpha = buttonsAlpha; bannerView?.alpha = buttonsAlpha
        dashButton?.alpha = buttonsAlpha; weaponButton?.alpha = buttonsAlpha; hudButtons?.alpha = buttonsAlpha
    }
    /** input.js inputApplyButtonsSize: settings "buttonsSize" (60..150) scales the touch buttons (the joystick is scaled natively). */
    private fun applyButtonsSize() {
        val k = SettingsStore.int(this, "buttonsSize").coerceIn(60, 150) / 100f
        for (v in listOf<View?>(dashButton, weaponButton, nukeButton, hudButtons)) v?.apply { scaleX = k; scaleY = k }
    }
    private var nukeButton: NukeButtonView? = null
    /** joy-right: the action buttons mirror to the other side at once (the margin stays, only the anchored side changes). */
    private fun applyJoyPosition() {
        val g = if (SettingsStore.str(this, "joyPos") == "right") Gravity.START else Gravity.END
        for (v in listOf<View?>(dashButton, weaponButton, fireButton, nukeButton)) {
            val lp = v?.layoutParams as? FrameLayout.LayoutParams ?: continue
            val mg = maxOf(lp.leftMargin, lp.rightMargin)
            lp.gravity = Gravity.BOTTOM or g
            if (g == Gravity.START) { lp.leftMargin = mg; lp.rightMargin = 0 } else { lp.rightMargin = mg; lp.leftMargin = 0 }
            v.layoutParams = lp
        }
    }
    private var levelUpOverlay: View? = null
    private var seenPoll = 0
    private var gameOverOverlay: View? = null
    @Suppress("DEPRECATION")
    private fun buzz(ms: Long) {
        try {
            val v = if (android.os.Build.VERSION.SDK_INT >= 31) (getSystemService(android.os.VibratorManager::class.java)).defaultVibrator
                    else getSystemService(android.content.Context.VIBRATOR_SERVICE) as android.os.Vibrator
            if (android.os.Build.VERSION.SDK_INT >= 26) v.vibrate(android.os.VibrationEffect.createOneShot(ms, 110)) else v.vibrate(ms)
        } catch (_: Throwable) { }
    }
    private val hudTick = object : Runnable {
        override fun run() {
            val view = gameView ?: return
            val bits = view.sfx()
            audio?.events(bits and 0xFF)
            if (bits and ((1 shl 5) or (1 shl 7)) != 0 && SettingsStore.bool(this@MainActivity, "haptics")) buzz(if (bits and (1 shl 7) != 0) 90L else 30L)  // owner: haptics on a hit / boss kill
            if (gameOverOverlay == null) audio?.music(if (bits and 256 != 0) "boss_a" else "game_a")  // the result screen keeps its victory/defeat track
            val cd = view.dashCooldown()
            lastDashCd = cd
            dashButton?.setCooldown(cd)
            val ns = view.nukeState()
            nukeButton?.apply {
                visibility = if (ns[0] > 0) View.VISIBLE else View.GONE
                alpha = (if (ns[1] > 0) 1f else .45f) * buttonsAlpha
                set(ns[1].toInt(), ns[2].toInt())
            }
            if (storyLevel == 0 && challengeItem == null && dailySeed == 0) {  // endlessStartWave -> saveGame
                val q = NativePlatform.nativeRunSaveSeq()
                if (q >= 0 && q != lastSaveSeq) { lastSaveSeq = q; RunSaveStore.save(this@MainActivity, NativePlatform.nativeRunSave()) }
            }
            val s = view.stats()
            if (s.size >= 9) {
                val ar = selectedLanguage == "ar"
                hudView?.golden = view.golden()
                hudView?.setYieldPoints(view.yieldPoints())
                hudView?.synergy = view.synergyCounts()
                run {  // a named synergy combo became active for the first time: remember it and say so
                    val found = view.synergyFound(); val known = SettingsStore.int(this@MainActivity, "synCombosFound")
                    if (found and known.inv() != 0) {
                        for (i in 0 until SynergyStrings.COUNT) if ((found shr i) and 1 == 1 && (known shr i) and 1 == 0)
                            android.widget.Toast.makeText(this@MainActivity, "✨ " + SynergyStrings.name(selectedLanguage, i) + " — " + SynergyStrings.desc(selectedLanguage, i), android.widget.Toast.LENGTH_LONG).show()
                        SettingsStore.setInt(this@MainActivity, "synCombosFound", known or found)
                    }
                }
                hudView?.update(s, view.boss(), view.nearestEnemy(), view.powers(), view.companionHud())
                if ((++seenPoll) % 20 == 0) InfoSeen.merge(this@MainActivity, view.seenMasks())  // info.js infoMarkSeen, throttled
                weaponButton?.let { b ->
                    val ws = view.weaponState()
                    val w = ws?.let { WeaponData.list.getOrNull(it[0]) }
                    fireButton?.let { fb ->
                        val show = ws != null && w != null && ws[1] == 1
                        val nv = if (show) View.VISIBLE else View.GONE
                        if (fb.visibility != nv) { fb.visibility = nv; if (!show) view.setFire(if (SettingsStore.str(this@MainActivity, "fireMode") == "hybrid") 2 else 1, false) }
                    }
                    if (ws == null || w == null) b.visibility = View.GONE
                    else { b.visibility = View.VISIBLE; b.set(if (ws[1] == 1) w.icon else "🔫", w.color, ws[2], ws[3], ws[1] == 1) }
                }
                challengeItem?.let { ci -> hudText?.let { ht -> val st = NativePlatform.nativeChallengeState(); ht.visibility = View.VISIBLE; ht.text = ci.goals.mapIndexed { gi, g -> (DailyText.goal(g, selectedLanguage)) + "  " + st.getOrElse(9 + gi) { 0f }.toInt().coerceAtMost(g.second) + "/" + g.second }.joinToString("\n") } }
                view.eventsCleared().let { n -> if (n > lastEventsCleared) bannerView?.show("✔", BannerStrings.t(selectedLanguage, "we_cleared"), Color.rgb(82, 247, 160)); lastEventsCleared = n }
                view.extraBanner().let { b -> if (b != 0 && b != lastExtraBanner) { lastExtraBanner = b; bannerView?.show(ExtraStrings.t(selectedLanguage, b and 255), "", Color.rgb(255, 209, 102)) } }
                // js/modes/endless.js: "WAVE N" announcement at every new wave (red on every 10th = boss wave, green on every 5th)
                if (s.size > 9 && s[9] <= 0f) {
                    val wv = s[3].toInt()
                    if (wv != lastWaveShown) {
                        if (wv > 1) bannerView?.show(HudStrings.wave(selectedLanguage) + " " + wv, "", if (wv % 10 == 0) Color.rgb(255, 107, 134) else if (wv % 5 == 0) Color.rgb(77, 255, 184) else Color.rgb(82, 247, 255), true)
                        lastWaveShown = wv
                    }
                }
                // js/modes/story.js: announcement at the start of a story level (boss = red crown + name, elite = green, otherwise "Level N")
                if (s.size > 9 && s[9] > 0f) {
                    val sl = s[9].toInt()
                    if (sl != lastStoryShown) {
                        lastStoryShown = sl
                        val L = selectedLanguage
                        val elite = mapOf("ar" to "نخبة", "en" to "Elite", "es" to "Élite", "zh" to "精英", "ja" to "エリート", "fr" to "Élite", "pt" to "Elite", "ru" to "Элита", "de" to "Elite", "id" to "Elit", "hi" to "एलीट", "tr" to "Elit")
                        if (sl % 10 == 0) {
                            val bn = InfoStoryData.bosses.getOrNull(sl / 10 - 1)?.let { it.names[L] ?: it.names["en"] } ?: ""
                            bannerView?.show("👑 $bn", "", Color.rgb(255, 107, 134), true)
                        } else if (sl % 10 == 9) bannerView?.show("⚔️ " + (elite[L] ?: "Elite"), "", Color.rgb(77, 255, 184), true)
                        else bannerView?.show(StatsStrings.t(L, "levelPrefix") + sl, "", Color.rgb(82, 247, 255), true)
                    }
                }
                val we = view.waveEvent()
                if (we != lastWaveEvent) {
                    lastWaveEvent = we
                    if (we in weIds.indices) bannerView?.show(weIcons[we] + " " + BannerStrings.t(selectedLanguage, "we_" + weIds[we]), BannerStrings.t(selectedLanguage, "we_" + weIds[we] + "_s").let { if (it.startsWith("we_")) "" else it }, weColors[we])
                }
                if (view.hazAlert()) bannerView?.show(BannerStrings.t(selectedLanguage, "hz_meteor_alert"), "", 0xFFFF7A59.toInt())
                if (storyLevel > 0 && s.size >= 12 && s[10] > 0.5f && !storyRecorded) { storyRecorded = true; StoryStore.record(this@MainActivity, storyLevel, s[11].toInt().coerceIn(1, 3)); if (NgPlus.onStoryComplete(this@MainActivity)) android.widget.Toast.makeText(this@MainActivity, "🌟 " + NgStrings.t(selectedLanguage, "ng_title") + " " + NgStrings.t(selectedLanguage, "ng_unlocked"), android.widget.Toast.LENGTH_LONG).show(); StoryStateStore.persist(this@MainActivity); payRunShards(); MetaStore.addShards(this@MainActivity, MetaStore.storyReward(this@MainActivity, storyLevel)) }
                payRunShards()
                if (s[3].toInt() > prefs.getInt("best_wave", 1)) prefs.edit().putInt("best_wave", s[3].toInt()).apply()
                if (storyLevel > 0 && s.size >= 12 && s[10] > 0.5f && s[7] < 0.5f && gameOverOverlay == null && !reviveBusy) {
                    // level cleared (finishStory): result screen with stars + reward, then Next / Retry / Menu (storyResult.js)
                    payRunShards(); view.runStats()?.let { AchStore.addRun(this@MainActivity, it) }; AchStore.syncUnlocks(this@MainActivity)
                    showGameOver(view, s)
                }
                else if (s[7] > 0.5f && gameOverOverlay == null && !reviveBusy && tryRevive(s)) { /* revived or prompt shown */ }
                else if (s[7] > 0.5f && gameOverOverlay == null && !reviveBusy) { if (storyLevel == 0 && challengeItem == null && dailySeed == 0) RunSaveStore.clear(this@MainActivity); payRunShards(); AchStore.addKills(this@MainActivity, s[8].toInt()); view.runStats()?.let { AchStore.addRun(this@MainActivity, it) }; AchStore.syncUnlocks(this@MainActivity); if (storyLevel == 0 && challengeItem == null) PlayGamesBridge.submitScore(this@MainActivity, "highest_wave", s[3].toLong()); if (challengeItem != null) showChallengeResult() else showGameOver(view, s) }
                else if (s[6] > 0.5f && levelUpOverlay == null && gameOverOverlay == null) {
                    val c = view.choices()
                    if (c.isNotEmpty()) showLevelUp(view, c, s[0].toInt())
                }
                else if (levelUpOverlay == null && gameOverOverlay == null) {
                    val rc = view.relicChoices()
                    if (rc.isNotEmpty()) showRelicChoice(view, rc)
                    else {
                        val wo = view.weaponOffer()
                        if (wo.isNotEmpty()) showWeaponSelect(view, wo)
                    }
                }
                view.relicFound().let { i -> RelicData.list.getOrNull(i)?.let { r -> bannerView?.show("💎 " + RelicData.t(selectedLanguage, "relic_found_short"), r.icon + " " + RelicData.t(selectedLanguage, r.id + "_name"), r.color) } }
            }
            handler.postDelayed(this, 100)
        }
    }

    private var storyLevel = 0
    private var storyRecorded = false

    private var dailySeed = 0
    private var dailyRecorded = false
    private var challengeItem: DailyItem? = null
    private var extraUsed = 0
    private var adUsed = 0
    private var reviveBusy = false

    private fun startGame(story: Int = 0, daily: Int = 0, challenge: DailyItem? = null, resume: Boolean = false) {
        lastSaveSeq = -1; shardsPaidWhole = -1
        screen = "game"
        boostActive = story == 0 && daily == 0 && challenge == null && AdHelperStore.boostArmed(this); boostCarry = 0.0  // adHelper wraps endlessStart only
        if (boostActive) { AdHelperStore.setBoostArmed(this, false); android.widget.Toast.makeText(this, "⚡ ×1.5 💎", android.widget.Toast.LENGTH_SHORT).show() }
        NativePlatform.nativeSetMeta(IntArray(MetaData.upgrades.size) { MetaStore.level(this, MetaData.upgrades[it].id) })
        runPrevBest = prefs.getInt("best_wave", 1) - 0; extraUsed = 0; adUsed = 0; reviveBusy = false; storyLevel = story; storyRecorded = false; dailySeed = daily; dailyRecorded = false; challengeItem = challenge
        if (audio == null) audio = GameAudio(this).also { it.onInterrupt = { handler.post { autoPauseNow("autoPauseAudio") } } }
        audio?.applySettings()
        val view = NativeGameView(this)
        gameView = view
        view.setRelicLevels(RelicStore.levels(this))
        view.setRelics(RelicStore.equippedIndices(this))
        view.setSkin(SkinStore.equipped(this))
        view.setDashAuto(SettingsStore.bool(this, "dashAuto"))
        view.setShake(SettingsStore.int(this, "shakeIntensity") / 100f)
        view.setSynergies(SettingsStore.bool(this, "synergies"))
        view.setCompanion(CompStore.activeIndex(this))  // -1 = none equipped
        view.setWeaponUpgrades(WeaponData.list.flatMap { w -> w.ups.map { WeaponStore.level(this, w.id, it.key) } }.toIntArray())
        if (challenge != null) NativePlatform.nativeStartChallenge(challenge.line, (System.nanoTime() and 0x7fffffffL).toInt()) else if (story > 0) { view.startStory(story, NgPlus.current(this)); StoryLoadoutStore.apply(this, view, story) } else if (daily > 0) view.startDaily(daily) else if (resume && NativePlatform.nativeRunLoad(RunSaveStore.text(this) ?: "")) { /* save.js loadGame: wave and build restored */ } else view.startEndless()
        val frame = FrameLayout(this)
        frame.addView(view, FrameLayout.LayoutParams(-1, -1))
        val hud = text("", 12f, Color.WHITE, true).apply { gravity = Gravity.END }
        frame.addView(hud, FrameLayout.LayoutParams(-2, -2, Gravity.TOP or Gravity.END).apply { topMargin = dp(10); rightMargin = dp(14) })
        hudText = hud
        hud.visibility = View.GONE
        hudView = InGameHudView(this, selectedLanguage).also { hv -> frame.addView(hv, FrameLayout.LayoutParams(-1, -1)); hv.setRelics(RelicStore.equippedIndices(this).map { RelicData.list[it].icon to RelicData.list[it].color }) }
        lastWaveShown = 0; lastStoryShown = 0; lastWaveEvent = -1; lastEventsCleared = 0; lastExtraBanner = 0; lastDashCd = 0f
        bannerView = BannerView(this).also { frame.addView(it, FrameLayout.LayoutParams(-1, -1)) }
        // original landscape.css: only #dashBtn mirrors with body.joy-right (right/left 120dp, bottom 36dp); nuke stays right in portrait
        val joyR = SettingsStore.str(this, "joyPos") == "right"
        val sideG = if (joyR) Gravity.START else Gravity.END
        val dashBtn = DashButtonView(this).apply {
            contentDescription = "Dash"
            setOnClickListener { view.dash() }  // the core plays the dash sound
        }
        frame.addView(dashBtn, FrameLayout.LayoutParams(dp(54), dp(54), Gravity.BOTTOM or sideG).apply { bottomMargin = dp(36); if (joyR) leftMargin = dp(120) else rightMargin = dp(120) })
        if (SettingsStore.bool(this, "dashAuto")) dashBtn.visibility = View.GONE
        dashButton = dashBtn
        // playerWeaponSwitch button: pistol <-> secondary; label shows the weapon in hand and its charges.
        val wsBtn = WeaponSwitchView(this).apply {
            visibility = View.GONE
            setOnClickListener {
                val ok = view.switchWeapon()
                val st = view.weaponState()
                if (ok) audio?.weaponSwap()
                else bannerView?.show("⚔", WeaponSelectStrings.t(selectedLanguage, if (st != null && st[0] >= 0) "weapon_noCharges" else "weapon_noSecondary"), Color.rgb(255, 209, 102))
            }
        }
        frame.addView(wsBtn, FrameLayout.LayoutParams(dp(46), dp(46), Gravity.BOTTOM or sideG).apply { bottomMargin = dp(118); if (joyR) leftMargin = dp(24) else rightMargin = dp(24) })  // owner 46: mirrors with the joystick side (input.js joyOnRight)  // hud-rim.css: 46px, right 24, bottom 118
        weaponButton = wsBtn
        // original #manualFireBtn: 90px red round button (right 24, bottom 150 + 26), only for a secondary weapon in manual / hybrid mode
        val fireMode = when (SettingsStore.str(this, "fireMode")) { "manual" -> 1; "hybrid" -> 2; else -> 0 }
        view.setFire(fireMode, false)
        val fireBtn = text("🔥\n" + (mapOf("ar" to "أطلق", "en" to "Fire", "de" to "Feuer", "id" to "Tembak", "es" to "Disparar", "zh" to "射击", "hi" to "फायर", "tr" to "Ateş", "ja" to "発射", "fr" to "Tirer", "pt" to "Atirar", "ru" to "Стрелять")[selectedLanguage] ?: "Fire"), 12f, Color.rgb(255, 77, 109), true).apply {
            gravity = Gravity.CENTER
            background = panelBackground(Color.rgb(255, 77, 109), Color.argb(238, 2, 4, 8)).apply { cornerRadius = dp(45).toFloat() }
            visibility = View.GONE
            setOnTouchListener { v, e ->
                when (e.actionMasked) {
                    MotionEvent.ACTION_DOWN -> { v.alpha = 1f; view.setFire(fireMode, true) }
                    MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> { v.alpha = buttonsAlpha; view.setFire(fireMode, false) }
                }
                true
            }
        }
        frame.addView(fireBtn, FrameLayout.LayoutParams(dp(90), dp(90), Gravity.BOTTOM or sideG).apply { bottomMargin = dp(176); if (joyR) leftMargin = dp(24) else rightMargin = dp(24) })  // owner 46: mirrors with the joystick side (input.js joyOnRight)
        fireButton = if (fireMode != 0) fireBtn else null
        val nukeBtn = NukeButtonView(this).apply {
            visibility = View.GONE
            setOnClickListener { if (view.nuke()) audio?.click() }
        }
        frame.addView(nukeBtn, FrameLayout.LayoutParams(dp(72), dp(72), Gravity.BOTTOM or sideG).apply { bottomMargin = dp(36); if (joyR) leftMargin = dp(24) else rightMargin = dp(24) })  // owner 46: mirrors with the joystick side (input.js joyOnRight)
        nukeButton = nukeBtn
        var hb: HudButtonsView? = null
        hb = HudButtonsView(this) { which ->
            if (which == 0) {
                if (pauseOverlay == null && !quickPaused) { quickPaused = true; gameView?.onPause(); hb?.paused = true }
                else { quickPaused = false; gameView?.onResume(); audio?.resume(); hb?.paused = false }
            } else if (which == 1) showStats()
            else showPause(openSettings = true)
        }
        frame.addView(hb, FrameLayout.LayoutParams(-2, -2, Gravity.TOP or Gravity.START).apply { topMargin = dp(44); leftMargin = dp(8) })  // hud-rim.css: #ctrlBtns stays top-left even with body.joy-right
        hb.rtl = selectedLanguage == "ar"
        hudButtons = hb
        root = frame
        applyButtonsOpacity(); applyButtonsSize()
        setContentView(frame)
        handler.post(hudTick)
    }

    private var quickPaused = false
    private var statsOverlay: View? = null
    private fun showStats() {
        val fr = root as? FrameLayout ?: return
        if (statsOverlay != null) return
        val wasPaused = quickPaused || pauseOverlay != null
        if (!wasPaused) gameView?.onPause()
        val st = gameView?.stats()
        val vals = HashMap<String, String>()
        if (st != null && st.size > 5) { vals["statLvl"] = "${st[0].toInt()}"; vals["statHp"] = "\u202A${Math.ceil(st[4].toDouble()).toInt()} / ${st[5].toInt()}\u202C" }
        gameView?.playerStats()?.let { a ->
            if (a.size >= 17) {
                fun f1(x: Float) = if (x == x.toInt().toFloat()) x.toInt().toString() else String.format(java.util.Locale.US, "%.1f", x)
                vals["statDmg"] = f1(a[0]); vals["statRate"] = f1(a[1]); vals["statSpeed"] = f1(a[2]); vals["statMagnet"] = f1(a[3])
                vals["statMulti"] = f1(a[4]); vals["statCrit"] = f1(a[5] * 100f) + "%"; vals["statCritDmg"] = "×" + f1(a[6]); vals["statBullet"] = f1(a[7])
                vals["statThorns"] = f1(a[8]); vals["statDuration"] = f1(a[9])
                vals["statPierce"] = f1(a[10]); vals["statLife"] = f1(a[11]); vals["statExplosive"] = f1(a[12]); vals["statHoming"] = f1(a[13]); vals["statRegen"] = f1(a[14]); vals["statXp"] = f1(a[15])
            }
        }
        val v = NativeStatsView(this, selectedLanguage, vals) {
            statsOverlay?.let { fr.removeView(it) }; statsOverlay = null
            if (!wasPaused) gameView?.onResume()
        }
        statsOverlay = v
        fr.addView(v, FrameLayout.LayoutParams(-1, -1))
    }
    private var pauseOverlay: View? = null
    private var resumeInGame = false
    private var settingsOpen = false  // in-game settings overlay: audio keeps running so volume changes are audible

    private fun showPause(openSettings: Boolean = false) {
        val frame = root ?: return
        if (pauseOverlay != null) return
        gameView?.onPause()  // owner 48: the music keeps playing while paused, like the original (only the app going to the background pauses audio)
        val overlay = PauseView(this, selectedLanguage) { action ->
            when (action) {
                PauseView.Action.RESUME -> resumeGame()
                PauseView.Action.SETTINGS -> showInGameSettings()
                PauseView.Action.MENU -> { resumeGame(); stopGame(); showMainMenu() }
            }
        }
        pauseOverlay = overlay
        frame.addView(overlay, FrameLayout.LayoutParams(-1, -1))
        if (openSettings) showInGameSettings()
    }

    /** settings.js autoPause: pause a running game when [key] (autoPauseBlur / autoPauseVisibility / autoPauseAudio) fired and both it and the master switch are on. */
    private fun autoPauseNow(key: String) {
        if (gameView == null || pauseOverlay != null || quickPaused || settingsOpen || levelUpOverlay != null || gameOverOverlay != null) return
        if (!SettingsStore.bool(this, "autoPause") || !SettingsStore.bool(this, key)) return
        showAutoPause()
    }

    /** autoPauseOverlay: the short "game paused - tap to resume" screen after returning from the background. */
    private fun showAutoPause() {
        val frame = root ?: return
        if (pauseOverlay != null) return
        gameView?.onPause()
        val v = AutoPauseView(this, selectedLanguage) { resumeGame() }
        pauseOverlay = v
        frame.addView(v, FrameLayout.LayoutParams(-1, -1))
    }

    private fun showInGameSettings() {
        val frame = root ?: return
        var settingsView: View? = null
        // the pause froze the sound engine, so volume changes were inaudible until the run resumed (owner review #8):
        // keep audio running while the settings are open, and give the sfx slider an audible preview
        audio?.resume(); settingsOpen = true
        settingsView = NativeSettingsView(this, selectedLanguage, { key -> audio?.applySettings(); if (key == "sfxVolume") UiSound.click(); gameView?.applyControls(); applyButtonsOpacity(); applyButtonsSize(); applyDashSetting(); if (key == "joyPos") applyJoyPosition() },
            onLanguage = {
                // owner 51: change the language during a run; the settings, the HUD and the pause screen follow immediately
                var langView: View? = null
                langView = NativeLanguageView(this, selectedLanguage) { code ->
                    frame.removeView(langView)
                    selectedLanguage = code
                    prefs.edit().putString("language", code).putBoolean("language_chosen", true).apply()
                    (settingsView as? NativeSettingsView)?.setLanguage(code)
                    hudView?.setLanguage(code)
                    pauseOverlay?.let { frame.removeView(it) }; pauseOverlay = null
                    showPause()
                    settingsView?.bringToFront()
                }
                frame.addView(langView, FrameLayout.LayoutParams(-1, -1))
            },
            onClose = { frame.removeView(settingsView); settingsOpen = false; resumeGame() }, showLanguage = true)  // owner: X of the in-game settings returns to the run (pause menu's Menu button still leaves to the main menu)
        frame.addView(settingsView, FrameLayout.LayoutParams(-1, -1))
    }

    /** dash.js dashAuto toggled from the in-game settings: the core flag and the manual dash button follow it at once. */
    private fun applyDashSetting() {
        val auto = SettingsStore.bool(this, "dashAuto")
        gameView?.setDashAuto(auto)
        gameView?.setShake(SettingsStore.int(this, "shakeIntensity") / 100f)
        gameView?.setSynergies(SettingsStore.bool(this, "synergies"))
        dashButton?.visibility = if (auto) View.GONE else View.VISIBLE
    }

    private fun resumeGame() {
        pauseOverlay?.let { root?.removeView(it) }
        pauseOverlay = null; quickPaused = false
        gameView?.onResume(); audio?.resume()
    }

    private fun stopGame() {
        if (gameView != null) payRunShards()  // owner 59: shards are paid instantly in the original; leaving a run mid-way used to lose them all
        pauseOverlay = null
        handler.removeCallbacks(hudTick)
        levelUpOverlay = null
        gameOverOverlay = null
        hudText = null; hudView = null; bannerView = null
        dashButton = null; weaponButton = null; fireButton = null; hudButtons = null
        nukeButton = null
        root = null
        gameView?.onPause()
        gameView = null
        audio?.music("menu_a")
    }

    private fun showGameOver(view: NativeGameView, s: FloatArray) {
        boostActive = false  // adHelper: the boost only lasts for the run it was armed for
        if (storyLevel > 0) {
            val win = s.size >= 12 && s[10] > 0.5f
            val lvl = storyLevel
            val v = StoryResultView(this, selectedLanguage, lvl, win, if (win) s[11].toInt().coerceIn(1, 3) else 0,
                MetaStore.storyReward(this, lvl), lvl < 200,
                { stopGame(); showLoadout(lvl + 1) }, { stopGame(); showLoadout(lvl) }, { stopGame(); showStory() })  // storyBackToMenu: opens the story level map
            gameOverOverlay = v
            root?.addView(v, FrameLayout.LayoutParams(-1, -1))
            audio?.music(if (win) "victory" else "defeat")  // musicPlayVictory / musicPlayDefeat
            return
        }
        val run = if (storyLevel == 0) NativePlatform.nativeRunShards().toInt() else 0
        val L = selectedLanguage
        val sum = view.runSummary()
        val sumChips = ArrayList<Triple<String, String, String>>()
        if (sum != null) {  // runSummary.js runSummaryRender
            sumChips.add(Triple("⏱", RunSummaryStrings.t(L, "sumTime"), (sum[0] / 60).toString() + ":" + (sum[0] % 60).toString().padStart(2, '0')))
            if (sum[1] > 0) sumChips.add(Triple("👑", RunSummaryStrings.t(L, "sumBosses"), sum[1].toString()))
            WeaponData.list.getOrNull(sum[2])?.let { w -> sumChips.add(Triple("⚔", RunSummaryStrings.t(L, "sumWeapon"), WeaponData.t(L, w.nameKey) + " · " + sum[3])) }
            if (sum[4] > 0) sumChips.add(Triple("🎯", RunSummaryStrings.t(L, "sumEvents"), sum[4].toString()))
            val diff = SettingsStore.str(this, "difficulty")
            if (challengeItem == null && diff != "normal" && diff.isNotEmpty()) sumChips.add(Triple(if (diff == "hard") "◆" else "☠", RunSummaryStrings.t(L, "difficulty"), RunSummaryStrings.t(L, "diff_")))
        }
        lateinit var overlay: View
        overlay = GameOverView(this, selectedLanguage, s[8].toInt(), s[3].toInt(), s[0].toInt(), run, MetaStore.shards(this),
            { runPrevBest = prefs.getInt("best_wave", 1); shardsPaidWhole = -1; boostActive = AdHelperStore.boostArmed(this); boostCarry = 0.0; if (boostActive) AdHelperStore.setBoostArmed(this, false); view.restart(); root?.removeView(overlay); gameOverOverlay = null },
            { stopGame(); showMainMenu() }, s.size >= 13 && s[12] > 0.5f, sumChips, if (challengeItem == null && s[3].toInt() > runPrevBest && runPrevBest > 1) RunSummaryStrings.t(selectedLanguage, "sumRecord") else null,
            if (run > 0 && storyLevel == 0) { done -> AdsBridge.showRewarded(this) { ok, _ -> if (ok) MetaStore.addShards(this, run); done(ok) } } else null,
            if (endlessRun() && adUsed < 3) 3 - adUsed else 0,
            if (endlessRun()) { done -> AdsBridge.showRewarded(this) { ok, _ ->  // gameover.js setupWatchAdButton: revive from the game-over screen
                if (ok && NativePlatform.nativeRevive()) { adUsed++; root?.removeView(overlay); gameOverOverlay = null; done(true) } else done(false)
            } } else null)
        gameOverOverlay = overlay
        root?.addView(overlay, FrameLayout.LayoutParams(-1, -1))
        audio?.music("defeat")
    }

    /** gameover.js / dailyChallengeHandleDeath: extra life from the shop first, then up to 3 rewarded-ad revives. True when the death was handled here. */
    /** Plain endless run (no story level, daily-challenge or seeded daily): its revive button lives on the game-over screen, like the original. */
    private fun endlessRun() = storyLevel == 0 && challengeItem == null && dailySeed == 0

    private fun tryRevive(s: FloatArray): Boolean {
        val won = (storyLevel > 0 && s.size >= 12 && s[10] > 0.5f) || (challengeItem != null && NativePlatform.nativeChallengeState()[1] > 0.5f)
        if (won || challengeItem?.line?.contains("noRevive=1") == true) return false
        val ar = selectedLanguage == "ar"
        if (extraUsed < MetaStore.level(this, "extraLife")) {
            if (!NativePlatform.nativeRevive()) return false
            extraUsed++
            android.widget.Toast.makeText(this, ("💖 " + ChallengeStrings.t(selectedLanguage, "extraLife") + " ") + extraUsed + "/" + MetaStore.level(this, "extraLife"), android.widget.Toast.LENGTH_SHORT).show()
            return true
        }
        if (adUsed >= 3 || endlessRun()) return false  // endless: the game-over screen offers «Watch Ad (n)» instead of a popup
        reviveBusy = true
        val box = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            gravity = Gravity.CENTER
            setBackgroundColor(Color.argb(235, 0, 0, 0))
            setPadding(dp(18), dp(12), dp(18), dp(12))
            isClickable = true
        }
        fun finish() { root?.removeView(box); reviveBusy = false }
        fun btn(label: String, strokeCol: Int, onClick: () -> Unit) = text(label, 15f, Color.WHITE, true).apply {
            background = panelBackground(strokeCol, Color.argb(200, 3, 5, 11)); setPadding(dp(18), dp(12), dp(18), dp(12)); setOnClickListener { onClick() }
        }
        box.addView(text("💖 " + ChallengeStrings.t(selectedLanguage, "revive_failed"), 26f, Color.rgb(77, 255, 184), true), LinearLayout.LayoutParams(-1, -2))
        box.addView(text(ChallengeStrings.t(selectedLanguage, "revive_chance_left") + "  " + (3 - adUsed) + "/3", 13f, Color.rgb(122, 136, 165), true), LinearLayout.LayoutParams(-1, -2).apply { topMargin = dp(8) })
        box.addView(btn(ChallengeStrings.t(selectedLanguage, "revive_watch_ad"), cyan) {
            AdsBridge.showRewarded(this) { ok, _ ->
                if (ok && NativePlatform.nativeRevive()) { adUsed++; finish() }
                else { adUsed = 3; finish() }  // ad failed: no more revive offers, the normal game-over follows
            }
        }, LinearLayout.LayoutParams(dp(230), -2).apply { topMargin = dp(18) })
        box.addView(btn(ChallengeStrings.t(selectedLanguage, "revive_give_up"), Color.rgb(21, 33, 47)) { adUsed = 3; finish() }, LinearLayout.LayoutParams(dp(230), -2).apply { topMargin = dp(12) })
        root?.addView(box, FrameLayout.LayoutParams(-1, -1))
        return true
    }

    /** Result of a daily challenge run: pays the reward once on success, retry on failure. */
    private fun showChallengeResult() {
        val item = challengeItem ?: return
        val ar = selectedLanguage == "ar"
        val st = NativePlatform.nativeChallengeState()
        val win = st[1] > 0.5f
        val paid = if (win && !dailyRecorded) { dailyRecorded = true; DailyChallenges.complete(this, item) } else 0
        val overlay = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            gravity = Gravity.CENTER
            setBackgroundColor(Color.argb(235, 0, 0, 0))
            setPadding(dp(18), dp(12), dp(18), dp(12))
            isClickable = true
        }
        overlay.addView(text(if (win) "🏆 " + ChallengeStrings.t(selectedLanguage, "dc_completed_msg") else "💀 " + ChallengeStrings.t(selectedLanguage, "revive_failed"), 28f, if (win) cyan else Color.rgb(255, 77, 109), true), LinearLayout.LayoutParams(-1, -2))
        overlay.addView(text(DailyText.title(item, selectedLanguage), 14f, Color.rgb(122, 136, 165), true), LinearLayout.LayoutParams(-1, -2).apply { topMargin = dp(8) })
        if (win) overlay.addView(text("💎 +$paid", 22f, Color.rgb(255, 209, 102), true), LinearLayout.LayoutParams(-1, -2).apply { topMargin = dp(14) })
        fun button(label: String, onClick: () -> Unit) = text(label, 15f, Color.WHITE, true).apply {
            background = panelBackground(cyan, Color.argb(200, 3, 5, 11)); setPadding(dp(18), dp(12), dp(18), dp(12)); setOnClickListener { onClick() }
        }
        if (!win) overlay.addView(button(MenuStrings.t(selectedLanguage, "retry").uppercase()) { stopGame(); startGame(challenge = item) }, LinearLayout.LayoutParams(dp(220), -2).apply { topMargin = dp(18) })
        overlay.addView(button(MenuStrings.t(selectedLanguage, "backToMenu").uppercase()) { stopGame(); showMainMenu() }, LinearLayout.LayoutParams(dp(220), -2).apply { topMargin = dp(12) })
        gameOverOverlay = overlay
        root?.addView(overlay, FrameLayout.LayoutParams(-1, -1))
        audio?.music(if (win) "victory" else "defeat")
    }

    private fun showLevelUp(view: NativeGameView, choices: IntArray, level: Int) {
        val ar = selectedLanguage == "ar"
        val overlay = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            gravity = Gravity.CENTER
            setBackgroundColor(Color.argb(235, 0, 0, 0))
            setPadding(dp(18), dp(12), dp(18), dp(12))
            isClickable = true
        }
        overlay.addView(text(MenuStrings.t(selectedLanguage, "levelup"), 30f, cyan, true).apply { setShadowLayer(dp(10).toFloat(), 0f, 0f, 0x8852F7FF.toInt()) }, LinearLayout.LayoutParams(-1, -2))
        overlay.addView(text(HudStrings.choose(selectedLanguage), 13f, Color.rgb(122, 136, 165), true), LinearLayout.LayoutParams(-1, -2).apply { bottomMargin = dp(14) })
        val rarNames = arrayOf("common", "rare", "epic", "legendary").map { SkinData.t(selectedLanguage, "rarity_$it") }
        val rarCols = intArrayOf(Color.rgb(174, 185, 213), Color.rgb(82, 247, 255), Color.rgb(167, 139, 250), Color.rgb(255, 209, 102))
        var pendingIdx = -1
        val cardViews = HashMap<Int, Triple<LinearLayout, TextView, (Boolean) -> GradientDrawable>>()
        fun clearPending() {
            cardViews[pendingIdx]?.let { (cd, ct, bg) -> cd.background = bg(false); ct.visibility = View.GONE }
            pendingIdx = -1
        }
        val pendingTimer = Runnable { clearPending() }
        for (i in 0 until choices.size / 3) {
            val info = UpgradeStrings.list.getOrNull(choices[i * 3]) ?: continue
            val lvl = choices[i * 3 + 1]
            val rar = choices[i * 3 + 2].coerceIn(0, 3)
            val rc = rarCols[rar]
            val surface = Color.rgb(6, 9, 16)
            fun cardBg(pending: Boolean) = GradientDrawable().apply {  // game-screens.css .choice.card-<rarity> / .pending-confirm
                cornerRadius = dp(16).toFloat()
                if (pending) { setColor(Color.rgb(8, 32, 26)); setStroke(dp(1) + 1, Color.rgb(77, 255, 184)) }
                else {
                    val tint = if (rar >= 2) (if (rar == 3) .09f else .08f) else 0f
                    if (tint > 0f) { orientation = GradientDrawable.Orientation.TL_BR; colors = intArrayOf(Color.rgb((10 + (Color.red(rc) - 10) * tint).toInt(), (16 + (Color.green(rc) - 16) * tint).toInt(), (32 + (Color.blue(rc) - 32) * tint).toInt()), surface) }
                    else setColor(surface)
                    setStroke(dp(1) + 1, (rc and 0xFFFFFF) or (if (rar == 0) 0x33000000 else if (rar == 1) 0x77000000 else if (rar == 2) 0x88000000.toInt() else 0xAA000000.toInt()))
                }
            }
            val card = LinearLayout(this).apply {
                orientation = LinearLayout.VERTICAL
                gravity = if (ar) Gravity.END else Gravity.START
                background = cardBg(false)
                if (rar == 3) elevation = dp(6).toFloat()
                setPadding(dp(16), dp(12), dp(16), dp(12))
            }
            val rtlDir = if (ar) View.LAYOUT_DIRECTION_RTL else View.LAYOUT_DIRECTION_LTR
            val head = LinearLayout(this).apply { orientation = LinearLayout.HORIZONTAL; gravity = Gravity.CENTER_VERTICAL; layoutDirection = rtlDir }
            head.addView(text(rarNames[rar], 10f, Color.rgb(6, 9, 16), true).apply {  // .rar-ribbon
                background = GradientDrawable().apply { cornerRadius = dp(6).toFloat(); setColor(rc) }
                setPadding(dp(8), dp(3), dp(8), dp(3))
            })
            val bonus = UpgradeKinds.bonusPct[rar]
            if (bonus > 0) head.addView(text("+$bonus%", 10f, Color.rgb(77, 255, 184), true).apply {  // .rar-bonus
                background = GradientDrawable().apply { cornerRadius = dp(6).toFloat(); setColor(Color.argb(24, 77, 255, 184)); setStroke(1, Color.argb(102, 77, 255, 184)) }
                setPadding(dp(7), dp(3), dp(7), dp(3))
            }, LinearLayout.LayoutParams(-2, -2).apply { marginStart = dp(6) })
            head.addView(View(this), LinearLayout.LayoutParams(0, 1, 1f))
            val kc = UpgradeKinds.color(info.id)
            head.addView(text(UpgradeKinds.label(selectedLanguage, info.id), 10f, kc, true).apply {  // .kind
                background = GradientDrawable().apply { cornerRadius = dp(6).toFloat(); setColor(Color.TRANSPARENT); setStroke(1, (kc and 0xFFFFFF) or 0x66000000) }
                setPadding(dp(8), dp(3), dp(8), dp(3))
            })
            card.addView(head, LinearLayout.LayoutParams(-1, -2))
            val titleRow = LinearLayout(this).apply { orientation = LinearLayout.HORIZONTAL; gravity = Gravity.CENTER_VERTICAL; layoutDirection = rtlDir }
            titleRow.addView(text(info.icon, 18f, Color.WHITE).apply {  // .card-icon
                gravity = Gravity.CENTER
                background = GradientDrawable().apply { cornerRadius = dp(10).toFloat(); setColor(Color.rgb(6, 9, 16)); setStroke(dp(1) + 1, rc) }
            }, LinearLayout.LayoutParams(dp(34), dp(34)))
            titleRow.addView(text(UpgradeI18n.name(selectedLanguage, info.id) ?: info.name, 15f, rc, true).apply { setPadding(dp(10), 0, dp(10), 0) }, LinearLayout.LayoutParams(0, -2, 1f))
            card.addView(titleRow, LinearLayout.LayoutParams(-1, -2).apply { topMargin = dp(6) })
            card.addView(text(UpgradeI18n.desc(selectedLanguage, info.id) ?: (if (ar) info.ar else info.en), 12f, Color.rgb(174, 185, 213)).apply { gravity = if (ar) Gravity.END else Gravity.START }, LinearLayout.LayoutParams(-1, -2).apply { topMargin = dp(6) })
            val lvRow = LinearLayout(this).apply {  // .card-level
                orientation = LinearLayout.HORIZONTAL; layoutDirection = View.LAYOUT_DIRECTION_LTR
                background = GradientDrawable().apply { cornerRadius = dp(8).toFloat(); setColor(Color.rgb(6, 9, 16)); setStroke(1, Color.rgb(36, 50, 74)) }
                setPadding(dp(9), dp(5), dp(9), dp(5))
            }
            lvRow.addView(text("Lv", 11f, Color.rgb(127, 140, 173), true), LinearLayout.LayoutParams(0, -2, 1f))
            lvRow.addView(text("$lvl → ${lvl + 1} / ${info.max}", 11f, Color.rgb(174, 185, 213), true))
            card.addView(lvRow, LinearLayout.LayoutParams(-1, -2).apply { topMargin = dp(8) })
            val confirmTxt = text(MenuStrings.t(selectedLanguage, "levelup_confirm"), 11f, Color.rgb(77, 255, 184), true).apply { visibility = View.GONE; gravity = Gravity.CENTER }
            card.addView(confirmTxt, LinearLayout.LayoutParams(-1, -2).apply { topMargin = dp(6) })
            cardViews[i] = Triple(card, confirmTxt) { p: Boolean -> cardBg(p) }
            card.setOnClickListener {  // levelup.js double-tap confirm: first tap arms (3 s), the second confirms
                if (pendingIdx != i) {
                    clearPending()
                    pendingIdx = i
                    card.background = cardBg(true); confirmTxt.visibility = View.VISIBLE
                    audio?.click()
                    handler.postDelayed(pendingTimer, 3000)
                } else {
                    handler.removeCallbacks(pendingTimer)
                    view.pick(i); root?.removeView(overlay); levelUpOverlay = null
                }
            }
            overlay.addView(card, LinearLayout.LayoutParams(-1, -2).apply { bottomMargin = dp(10) })
        }
        // reroll: luck (level 4) / free / rewarded ad / used up
        val state = view.rerollState()
        val key = arrayOf("levelup_reroll_luck", "levelup_reroll", "levelup_reroll_ad", "levelup_reroll_used")[state.coerceIn(0, 3)]
        val icon = arrayOf("🍀 ", "🔄 ", "🎬 ", "✕ ")[state.coerceIn(0, 3)]
        fun redraw(adWatched: Boolean) {
            if (levelUpOverlay !== overlay || !view.reroll(adWatched)) return
            root?.removeView(overlay); levelUpOverlay = null
            val c = view.choices()
            if (c.isNotEmpty()) showLevelUp(view, c, level)
        }
        var busy = false
        val reroll = text(icon + RerollStrings.t(selectedLanguage, key), 15f, Color.WHITE, true)
        reroll.background = panelBackground(Color.rgb(21, 33, 47), Color.argb(200, 3, 5, 11))
        reroll.setPadding(dp(18), dp(12), dp(18), dp(12))
        reroll.setOnClickListener {
            when (state) {
                0, 1 -> redraw(false)
                2 -> if (!busy) { busy = true; AdsBridge.showRewarded(this) { ok, _ -> busy = false; if (ok) redraw(true) } }
            }
        }
        if (state == 3) { reroll.isEnabled = false; reroll.alpha = .5f }
        overlay.addView(reroll, LinearLayout.LayoutParams(dp(230), -2).apply { topMargin = dp(4) })
        levelUpOverlay = overlay
        root?.addView(overlay, FrameLayout.LayoutParams(-1, -1))
    }

    /** relics.js _relicsShowChoice; shares levelUpOverlay so the two choice screens never stack. */
    private fun showRelicChoice(view: NativeGameView, choices: IntArray) {
        val ar = selectedLanguage == "ar"
        val overlay = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            gravity = Gravity.CENTER
            setBackgroundColor(Color.argb(235, 0, 0, 0))
            setPadding(dp(18), dp(12), dp(18), dp(12))
            isClickable = true
        }
        overlay.addView(text(RelicData.t(selectedLanguage, "relic_choose_title"), 24f, cyan, true), LinearLayout.LayoutParams(-1, -2).apply { bottomMargin = dp(14) })
        val evos = view.relicEvolutions()
        choices.forEachIndexed { slot, i ->
            val r = RelicData.list.getOrNull(i) ?: return@forEachIndexed
            val lvl = RelicStore.level(this, r.id)
            val card = LinearLayout(this).apply {
                orientation = LinearLayout.VERTICAL
                background = GradientDrawable().apply { cornerRadius = dp(16).toFloat(); setColor(Color.rgb(6, 9, 16)); setStroke(dp(2), r.color) }
                setPadding(dp(16), dp(12), dp(16), dp(12))
                setOnClickListener { view.pickRelic(slot); root?.removeView(overlay); levelUpOverlay = null }
            }
            val name = r.icon + "  " + RelicData.t(selectedLanguage, r.id + "_name") + if (lvl > 1) " · " + RelicData.t(selectedLanguage, "relic_level") + " " + lvl else ""
            card.addView(text(name, 15f, Color.rgb(232, 244, 255), true).apply { gravity = if (ar) Gravity.END else Gravity.START }, LinearLayout.LayoutParams(-1, -2))
            card.addView(text(RelicData.t(selectedLanguage, r.id + "_desc"), 12f, Color.rgb(174, 185, 213)).apply { gravity = if (ar) Gravity.END else Gravity.START }, LinearLayout.LayoutParams(-1, -2).apply { topMargin = dp(6) })
            EvoStrings.list.getOrNull(evos.getOrElse(slot * 2) { -1 })?.let { e ->
                val matches = evos.getOrElse(slot * 2 + 1) { 0 } == 1
                val weapon = WeaponData.list.firstOrNull { it.id == e.weapon }?.let { WeaponData.t(selectedLanguage, it.nameKey) } ?: e.weapon
                val line = if (matches) "⚡ " + EvoStrings.t(selectedLanguage, "relic_evolves_yours")
                    else "⚡ " + EvoStrings.t(selectedLanguage, "relic_evolves") + ": " + weapon + " → " + EvoStrings.t(selectedLanguage, "evo_" + e.id + "_name")
                card.addView(text(line, 11f, if (matches) Color.rgb(255, 209, 102) else Color.rgb(127, 140, 173), true).apply { gravity = if (ar) Gravity.END else Gravity.START }, LinearLayout.LayoutParams(-1, -2).apply { topMargin = dp(6) })
            }
            overlay.addView(card, LinearLayout.LayoutParams(-1, -2).apply { bottomMargin = dp(10) })
        }
        levelUpOverlay = overlay
        root?.addView(overlay, FrameLayout.LayoutParams(-1, -1))
    }

    /** weaponSelect.js openWeaponSelect; offer = [forced, w0, w1, w2]. Shares levelUpOverlay like the relic choice. */
    private fun showWeaponSelect(view: NativeGameView, offer: IntArray) {
        val ar = selectedLanguage == "ar"
        val forced = offer[0] == 1
        val cur = view.weaponState()?.get(0) ?: -1
        // weaponSelect.js buildWeaponCard + game-screens.css § 3 (.weapon-choice): accent bar, 56dp icon box, name / tag chip / desc / stat chips
        val lang = selectedLanguage
        val scroll = android.widget.ScrollView(this).apply { setBackgroundColor(Color.BLACK); isFillViewport = true; isClickable = true; isVerticalScrollBarEnabled = false }
        val overlay = LinearLayout(this).apply { orientation = LinearLayout.VERTICAL; gravity = Gravity.CENTER; setPadding(dp(14), dp(18), dp(14), dp(14)) }
        scroll.addView(overlay, FrameLayout.LayoutParams(-1, -2, Gravity.CENTER))
        fun close() { root?.removeView(scroll); levelUpOverlay = null }
        fun box(fill: Int, stroke: Int, r: Float, sw: Float = 1f) = GradientDrawable().apply { cornerRadius = dp(r.toInt()).toFloat(); setColor(fill); setStroke(maxOf(1, (sw * resources.displayMetrics.density).toInt()), stroke) }
        val gold = Color.rgb(255, 209, 102)
        overlay.addView(text(WeaponSelectStrings.t(lang, "weaponSelect_title"), 26f, gold, true).apply { gravity = Gravity.CENTER; letterSpacing = .1f; setShadowLayer(24f, 0f, 0f, 0x88FFD166.toInt()) }, LinearLayout.LayoutParams(-1, -2))
        overlay.addView(text(WeaponSelectStrings.sub(lang), 11f, Color.rgb(100, 116, 139), true).apply { gravity = Gravity.CENTER }, LinearLayout.LayoutParams(-1, -2).apply { topMargin = dp(8); bottomMargin = dp(16) })
        for (slot in 0 until offer.size - 1) {
            val w = WeaponData.list.getOrNull(offer[slot + 1]) ?: continue
            val isCur = offer[slot + 1] == cur
            val card = FrameLayout(this).apply {
                background = box(Color.rgb(6, 9, 16), Color.rgb(36, 50, 74), 16f, 1.5f); clipToOutline = true
                setOnClickListener { view.weaponPick(slot); UiSound.sfxName("weapon_equip"); close() }
            }
            // supportsRtl is off, so the right-to-left order is built by hand: icon on the right, text aligned to the right, bar on the right edge
            val side = if (ar) Gravity.END else Gravity.START
            val row = LinearLayout(this).apply { orientation = LinearLayout.HORIZONTAL; gravity = Gravity.CENTER_VERTICAL; setPadding(dp(if (ar) 14 else 16), dp(14), dp(if (ar) 16 else 14), dp(14)) }
            val iconBox = text(w.icon, 26f, w.color, true).apply { gravity = Gravity.CENTER; background = box(Color.rgb(6, 9, 16), w.color, 14f, 1.5f) }
            val info = LinearLayout(this).apply { orientation = LinearLayout.VERTICAL }
            fun add(v: View, top: Int, g: Int = side) { info.addView(v, LinearLayout.LayoutParams(-2, -2).apply { gravity = g; topMargin = dp(top) }) }
            add(text(WeaponData.t(lang, w.nameKey), 15f, Color.rgb(224, 242, 254), true), 0)
            add(text(WeaponData.t(lang, w.tagKey), 10f, w.color, true).apply { setPadding(dp(8), dp(3), dp(8), dp(3)); background = box(Color.rgb(6, 9, 16), w.color, 6f) }, 5)
            add(text(WeaponData.t(lang, w.descKey), 12f, Color.rgb(148, 163, 184)).apply { gravity = side }, 5)
            val st = WeaponData.cardStats[w.id]
            if (st != null) {
                val chips = LinearLayout(this).apply { orientation = LinearLayout.HORIZONTAL }
                for (t in listOf("⚔ ${st.first}", "🔋 ${st.second}", "⚡ " + "%.1f/s".format(java.util.Locale.US, 1f / st.third)))
                    chips.addView(text(t, 11f, Color.rgb(203, 213, 225), true).apply { typeface = android.graphics.Typeface.create(android.graphics.Typeface.MONOSPACE, android.graphics.Typeface.BOLD); setPadding(dp(8), dp(4), dp(8), dp(4)); background = box(Color.rgb(6, 9, 16), Color.rgb(36, 50, 74), 8f) }, LinearLayout.LayoutParams(-2, -2).apply { leftMargin = dp(3); rightMargin = dp(3) })
                add(chips, 7)
            }
            val iconLp = LinearLayout.LayoutParams(dp(56), dp(56)).apply { if (ar) leftMargin = dp(14) else rightMargin = dp(14) }
            val infoLp = LinearLayout.LayoutParams(0, -2, 1f)
            if (ar) { row.addView(info, infoLp); row.addView(iconBox, iconLp) } else { row.addView(iconBox, iconLp); row.addView(info, infoLp) }
            card.addView(row, FrameLayout.LayoutParams(-1, -2))
            // the accent bar must not be match_parent in a wrap_content FrameLayout (it stretched the whole card): size it to the row after layout
            val bar = View(this).apply { setBackgroundColor(w.color) }
            card.addView(bar, FrameLayout.LayoutParams(dp(3), dp(1), side))
            row.addOnLayoutChangeListener { _, _, t, _, bt, _, _, _, _ -> if (bar.layoutParams.height != bt - t) { bar.layoutParams.height = bt - t; bar.requestLayout() } }
            if (isCur) card.addView(text(WeaponSelectStrings.t(lang, "weaponSelect_current"), 10f, Color.rgb(6, 9, 16), true).apply {
                setPadding(dp(8), dp(3), dp(8), dp(3)); background = GradientDrawable(GradientDrawable.Orientation.TL_BR, intArrayOf(Color.rgb(255, 209, 102), Color.rgb(255, 159, 67))).apply { cornerRadius = dp(6).toFloat() }
            }, FrameLayout.LayoutParams(-2, -2, Gravity.TOP or (if (ar) Gravity.START else Gravity.END)).apply { topMargin = dp(8); leftMargin = dp(8); rightMargin = dp(8) })
            overlay.addView(card, LinearLayout.LayoutParams(-1, -2).apply { bottomMargin = dp(10) })
        }
        if (!forced) {
            val label = if (cur >= 0) WeaponSelectStrings.t(lang, "weaponSelect_keep") + " (" + WeaponData.t(lang, WeaponData.list[cur].nameKey) + ")" else WeaponSelectStrings.t(lang, "weaponSelect_skip")
            overlay.addView(text(label, 14f, Color.rgb(148, 163, 184), true).apply {
                gravity = Gravity.CENTER; setPadding(dp(14), dp(14), dp(14), dp(14)); background = box(Color.rgb(6, 9, 16), Color.rgb(36, 50, 74), 14f, 1.5f)
                setOnClickListener { view.weaponPick(-1); UiSound.sfxName("weapon_discard"); close() }
            }, LinearLayout.LayoutParams(-1, -2))
        }
        levelUpOverlay = scroll
        root?.addView(scroll, FrameLayout.LayoutParams(-1, -1))
    }

    override fun onWindowFocusChanged(hasFocus: Boolean) {
        super.onWindowFocusChanged(hasFocus)
        if (hasFocus) applyImmersiveMode()
        // owner: a notification (shade / heads-up) must not pause the game; leaving the app is handled by onPause()
    }

    override fun onDestroy() { AdsBridge.destroy(); super.onDestroy() }

    override fun onPause() {
        CloudSave.syncIfDue(this)  // owner: keep the Play Games cloud save current (never in debug builds, at most every 2 minutes)
        resumeInGame = gameView != null && pauseOverlay == null && SettingsStore.bool(this, "autoPause") &&
            SettingsStore.bool(this, "autoPauseVisibility")  // settings.js onBlur / onVisibilityChange: both are "app left the foreground" on Android
        audio?.pause()
        AdsBridge.pauseBanner()
        gameView?.onPause()
        SaveManager.backup(this)  // D7
        super.onPause()
    }

    override fun onResume() {
        super.onResume()
        AdsBridge.resumeBanner()
        BillingBridge.recheck()
        // owner review #14: coming back from the phone's home screen must not restart a run the player had paused
        // (pause menu / in-game settings open, or the quick-pause button); auto-paused runs return to the pause menu
        val stayPaused = gameView != null && (pauseOverlay != null || quickPaused || resumeInGame)
        if (!stayPaused) gameView?.onResume()
        if (!stayPaused || settingsOpen) audio?.resume()
        applyImmersiveMode()
        if (resumeInGame) { resumeInGame = false; showAutoPause() }
    }

    private var exitConfirm: View? = null
    /** exitGame.js: confirmation modal before leaving the game. */
    private fun showExitConfirm() {
        if (exitConfirm != null) return
        UiSound.click()
        val v = ExitConfirmView(this, selectedLanguage, { finish() }, { exitConfirm?.let { (it.parent as? android.view.ViewGroup)?.removeView(it) }; exitConfirm = null })
        exitConfirm = v
        addContentView(v, android.view.ViewGroup.LayoutParams(-1, -1))
    }

    override fun onBackPressed() {
        exitConfirm?.let { (it.parent as? android.view.ViewGroup)?.removeView(it); exitConfirm = null; return }
        if (gameView == null && screen == "menu") { showExitConfirm(); return }
        if (gameView == null && screen != "menu" && screen != "loading") { showMainMenu(); return }
        if (gameView != null) {
            if (pauseOverlay != null) resumeGame() else showPause()
        } else {
            super.onBackPressed()
        }
    }
}
