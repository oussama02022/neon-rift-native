package com.oussama.neonrift

import android.content.Context
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.graphics.Canvas
import android.graphics.Paint
import android.graphics.Rect
import android.opengl.GLES30
import android.opengl.GLSurfaceView
import android.opengl.GLUtils
import android.view.MotionEvent
import android.view.View

class NativeGameView(context: Context) : GLSurfaceView(context), View.OnTouchListener {
    private val gameRenderer = GameRenderer()
    private var joystickPointerId = MotionEvent.INVALID_POINTER_ID

    init {
        setEGLContextClientVersion(3)
        setEGLConfigChooser(8, 8, 8, 0, 0, 0)  // the game is 2D: no depth/stencil buffers (the default chooser asks for a 16-bit depth buffer that is cleared/stored every frame)
        preserveEGLContextOnPause = true
        setRenderer(gameRenderer)
        renderMode = RENDERMODE_CONTINUOUSLY
        setOnTouchListener(this)
        applyControls()
    }

    private data class JoystickGeometry(val centerX: Float, val centerY: Float, val radius: Float)

    private fun joystickGeometry(): JoystickGeometry {
        val density = resources.displayMetrics.density
        val widthDp = width / density
        val heightDp = height / density
        val portrait = widthDp < heightDp
        val size: Float
        val left: Float
        val bottom: Float
        when {
            portrait && widthDp <= 520f -> { size = 140f; left = 18f; bottom = 24f }
            portrait -> { size = 128f; left = 24f; bottom = 30f }
            heightDp < 400f -> { size = 92f; left = 12f; bottom = 12f }
            widthDp >= 900f -> { size = 140f; left = 30f; bottom = 30f }
            else -> { size = 110f; left = 16f; bottom = 16f }
        }
        val px = density
        return JoystickGeometry(
            (left + size * uiScale / 2f) * px,
            height - (bottom + size * uiScale / 2f) * px,
            size * uiScale * px / 2f
        )
    }

    /** input.js: controlType (static / direct / dynamic), joyPos and directSensitivity from the settings; call before and during a run. */
    /** settings.js fpsCap: 30 = draw every other vsync; the simulation keeps its fixed 60 Hz step, only the number of frames changes. */
    @Volatile private var fps30 = false
    private var lastFrameNs = 0L
    fun applyControls() {
        fps30 = SettingsStore.str(context, "fpsCap") == "30"
        controlMode = when (SettingsStore.str(context, "controlType")) { "direct-touch" -> 1; "joystick-dynamic" -> 2; else -> 0 }
        joyRight = SettingsStore.str(context, "joyPos") == "right"
        val sens = SettingsStore.int(context, "directSensitivity") / 100f
        uiScale = SettingsStore.int(context, "buttonsSize").coerceIn(60, 150) / 100f
        val aq = SettingsStore.bool(context, "autoQuality")
        queueEvent { try { nativeSetAutoQuality(aq); nativeSetFps30(fps30); nativeSetControls(controlMode, joyRight, sens); nativeSetUiScale(uiScale) } catch (e: UnsatisfiedLinkError) { } }
        applyResolution()
    }
    private var controlMode = 0
    private var joyRight = false
    /** surface pixels / view pixels: gfxResolution below 1 renders to a smaller surface that the compositor scales up. */
    @Volatile private var surfScale = 1f
    private var wantScale = 1f
    private external fun nativeSetAutoQuality(on: Boolean)
    private external fun nativeQuality(): FloatArray
    /** quality.js gfxResolution: min(user choice 0.5..2, auto-quality cap); the surface is only ever reduced (1 = full device resolution). */
    fun applyResolution() {
        val p = SettingsStore.int(context, "gfxResolution").coerceIn(0, 100)
        val user = if (p <= 50) .5f + p / 50f * .5f else 1f + (p - 50) / 50f
        val cap = try { nativeQuality()[4] } catch (e: UnsatisfiedLinkError) { 2f }
        val k = minOf(user, cap, 1f).coerceIn(.5f, 1f)
        if (kotlin.math.abs(k - wantScale) < .01f) return
        wantScale = k
        post {
            if (k >= .99f) holder.setSizeFromLayout() else holder.setFixedSize((width * k).toInt().coerceAtLeast(2), (height * k).toInt().coerceAtLeast(2))
        }
    }
    private val qualityTick = object : Runnable { override fun run() { applyResolution(); postDelayed(this, 1500) } }
    override fun onAttachedToWindow() { super.onAttachedToWindow(); postDelayed(qualityTick, 1500) }
    override fun onDetachedFromWindow() { removeCallbacks(qualityTick); super.onDetachedFromWindow() }
    private var uiScale = 1f
    private external fun nativeSetUiScale(k: Float)
    private external fun nativeSetControls(mode: Int, right: Boolean, sens: Float)

    private fun isInsideDefaultJoystick(x: Float, y: Float): Boolean {
        if (controlMode != 0) return true  // direct / dynamic: any touch that reaches the game view (the HUD buttons are separate views)
        val joy = joystickGeometry()
        val dx = x - (if (joyRight) width - joy.centerX else joy.centerX)
        val dy = y - joy.centerY
        return dx * dx + dy * dy <= joy.radius * joy.radius
    }

    override fun onTouch(view: View?, event: MotionEvent): Boolean {
        when (event.actionMasked) {
            MotionEvent.ACTION_DOWN, MotionEvent.ACTION_POINTER_DOWN -> {
                if (joystickPointerId == MotionEvent.INVALID_POINTER_ID) {
                    val index = event.actionIndex
                    val x = event.getX(index)
                    val y = event.getY(index)
                    if (isInsideDefaultJoystick(x, y)) {
                        joystickPointerId = event.getPointerId(index)
                        queueEvent { nativeTouch(x * surfScale, y * surfScale, 0) }
                    }
                }
            }

            MotionEvent.ACTION_MOVE -> {
                if (joystickPointerId != MotionEvent.INVALID_POINTER_ID) {
                    val index = event.findPointerIndex(joystickPointerId)
                    if (index >= 0) {
                        val x = event.getX(index)
                        val y = event.getY(index)
                        queueEvent { nativeTouch(x * surfScale, y * surfScale, 1) }
                    }
                }
            }

            MotionEvent.ACTION_UP, MotionEvent.ACTION_POINTER_UP -> {
                val index = event.actionIndex
                if (event.getPointerId(index) == joystickPointerId) {
                    joystickPointerId = MotionEvent.INVALID_POINTER_ID
                    queueEvent { nativeTouch(event.getX(index) * surfScale, event.getY(index) * surfScale, 2) }
                }
            }

            MotionEvent.ACTION_CANCEL -> {
                joystickPointerId = MotionEvent.INVALID_POINTER_ID
                queueEvent { nativeTouch(0f, 0f, 2) }
            }
        }
        return true
    }

    /** difficulty.js: the saved choice (normal / hard / nightmare) scales the enemies of the next endless run; no effect on story or the daily challenge. */
    fun applyDifficulty() {
        val level = when (SettingsStore.str(context, "difficulty")) { "hard" -> 1; "nightmare" -> 2; else -> 0 }
        try { nativeSetDifficulty(level) } catch (e: UnsatisfiedLinkError) { }
    }
    private external fun nativeSetDifficulty(level: Int)

    fun restart() { applyDifficulty(); nativeRestart() }
    fun nuke(): Boolean = nativeNuke()
    /** [unlocked 0/1, ready 0..3, charge 0..100] */
    fun nukeState(): FloatArray = nativeNukeState()
    fun startStory(level: Int, ngPlus: Int = 0) = nativeStartStory(level, ngPlus)
    /** seed e.g. yyyymmdd; mutator = seed % 5 (0 glass cannon, 1 swarm, 2 armored, 3 fast, 4 frail+regen) */
    fun startDaily(seed: Int) = nativeStartDaily(seed)
    fun startEndless() { applyDifficulty(); nativeStartEndless() }
    /** Indices into the native relic table (kRelics in Data.h). */
    fun setRelics(ids: IntArray) = nativeSetRelics(ids)
    fun setRelicLevels(levels: IntArray) = nativeSetRelicLevels(levels)
    fun relicChoices(): IntArray = nativeRelicChoices()
    fun relicEvolutions(): IntArray = nativeRelicEvolutions()
    fun pickRelic(slot: Int) = nativePickRelic(slot)
    fun relicFound(): Int = nativeRelicFound()
    /** 12 weapons x 3 upgrade levels, in WeaponData.list order. */
    fun setWeaponUpgrades(levels: IntArray) = nativeSetWeaponUpgrades(levels)
    private external fun nativeSetWeaponUpgrades(levels: IntArray)
    fun setFire(mode: Int, held: Boolean) { try { nativeSetFire(mode, held) } catch (e: UnsatisfiedLinkError) {} }
    fun dash(): Boolean = nativeDash()
    fun dashCooldown(): Float = nativeDashCooldown()
    /** Sound bits since last call; bit 8 set while a boss is alive. */
    fun sfx(): Int = nativeSfx()
    /** [level, xp, xpNext, wave, hp, maxHp, levelUpPending, gameOver, kills, storyLevel, storyWon, storyStars] */
    fun stats(): FloatArray = nativeStats()
    /** [bossKills, nukes, noDamageWaves, weaponsUsedMask, bestLevel, weaponKills x12] of the current run (lifetime achievements). */
    private external fun nativePerf(): FloatArray
    private external fun nativeSetFps30(on: Boolean)
    fun perf(): FloatArray? = try { nativePerf() } catch (e: UnsatisfiedLinkError) { null }
    fun runStats(): FloatArray? = try { nativeRunStats() } catch (e: UnsatisfiedLinkError) { null }
    private external fun nativeRunStats(): FloatArray
    /** [active 0/1, hp, maxHp, phase]; null until the core exposes nativeBoss (plan request 25). */
    fun boss(): FloatArray? = try { nativeBoss() } catch (e: UnsatisfiedLinkError) { null }
    /** [damage, fireRate, speed, magnet, multi, crit, critDmg, bulletSize, thorns, powerDuration, pierce, lifesteal, explosive, homing, regen, xpBonus, enemiesLeft]; null until nativePlayerStats exists (request 25). */
    fun playerStats(): FloatArray? = try { nativePlayerStats() } catch (e: UnsatisfiedLinkError) { null }
    private external fun nativeBoss(): FloatArray
    fun waveEvent(): Int = try { nativeWaveEvent() } catch (e: UnsatisfiedLinkError) { -1 }
    /** [found 0/1, distance in world units (1 = half the screen height), screen angle]; null before the core exposes it. */
    fun yieldPoints(): FloatArray? = try { nativeYieldPoints() } catch (e: UnsatisfiedLinkError) { null }
    private external fun nativeYieldPoints(): FloatArray
    fun nearestEnemy(): FloatArray? = try { nativeNearestEnemy() } catch (e: UnsatisfiedLinkError) { null }
    private external fun nativeNearestEnemy(): FloatArray
    /** [shown 0/1, distance in world units, screen angle, seconds left] of the golden enemy. */
    fun golden(): FloatArray? = try { nativeGolden() } catch (e: UnsatisfiedLinkError) { null }
    private external fun nativeGolden(): FloatArray
    /** Seconds left of the six temporary powers [pierce, lifesteal, explosive, homing, regen, xp]; null before the core exposes it. */
    fun seenMasks(): LongArray? = try { nativeSeen() } catch (e: UnsatisfiedLinkError) { null }
    private external fun nativeSeen(): LongArray
    fun powers(): FloatArray? = try { nativePowers() } catch (e: UnsatisfiedLinkError) { null }
    private external fun nativePowers(): FloatArray
    /** weaponSelect: [forced 0/1, w0, w1, w2] (kWeapons indices) while the choice is open, else empty. */
    fun weaponOffer(): IntArray = try { nativeWeaponOffer() } catch (e: UnsatisfiedLinkError) { IntArray(0) }
    fun weaponPick(slot: Int) = try { nativeWeaponPick(slot) } catch (e: UnsatisfiedLinkError) { }
    /** [secondary weapon or -1, 1 = secondary in hand / 0 = pistol, charges, max charges, exhausted]. */
    fun weaponState(): IntArray? = try { nativeWeaponState() } catch (e: UnsatisfiedLinkError) { null }
    fun switchWeapon(): Boolean = try { nativeSwitchWeapon() } catch (e: UnsatisfiedLinkError) { false }
    fun eventsCleared(): Int = try { nativeEventsCleared() } catch (e: UnsatisfiedLinkError) { 0 }
    private external fun nativeEventsCleared(): Int
    fun extraBanner(): Int = try { nativeExtraBanner() } catch (e: UnsatisfiedLinkError) { 0 }
    private external fun nativeExtraBanner(): Int
    /** [seconds, bosses, top weapon index or -1, its kills, events cleared] of the current run. */
    fun runSummary(): IntArray? = try { nativeRunSummary() } catch (e: UnsatisfiedLinkError) { null }
    private external fun nativeRunSummary(): IntArray
    fun setCompanion(idx: Int) = try { nativeSetCompanion(idx) } catch (e: UnsatisfiedLinkError) { }
    fun companionHud(): FloatArray? = try { nativeCompanionHud() } catch (e: UnsatisfiedLinkError) { null }
    private external fun nativeSetCompanion(idx: Int)
    private external fun nativeCompanionHud(): FloatArray
    fun equipWeapon(idx: Int) = try { nativeEquipWeapon(idx) } catch (e: UnsatisfiedLinkError) { }
    private external fun nativeEquipWeapon(idx: Int)
    private external fun nativeWeaponOffer(): IntArray
    private external fun nativeWeaponPick(slot: Int)
    private external fun nativeWeaponState(): IntArray
    private external fun nativeSwitchWeapon(): Boolean
    fun hazAlert(): Boolean = try { nativeHazAlert() } catch (e: UnsatisfiedLinkError) { false }
    private external fun nativeWaveEvent(): Int
    private external fun nativeHazAlert(): Boolean
    private external fun nativePlayerStats(): FloatArray
    /** Pairs of (upgradeId, currentLevel); empty if no level-up is pending. */
    fun choices(): IntArray = nativeChoices()
    fun rerollState(): Int = nativeRerollState()
    fun reroll(adWatched: Boolean): Boolean = nativeReroll(adWatched)
    fun pick(slot: Int) = nativePick(slot)

    private external fun nativeSetFire(mode: Int, held: Boolean)
    private external fun nativeDash(): Boolean
    private external fun nativeDashCooldown(): Float
    private external fun nativeSetRelics(ids: IntArray)
    private external fun nativeSetRelicLevels(levels: IntArray)
    private external fun nativeRelicChoices(): IntArray
    private external fun nativeRelicEvolutions(): IntArray
    private external fun nativePickRelic(slot: Int)
    private external fun nativeRelicFound(): Int
    private external fun nativeStartDaily(seed: Int)
    private external fun nativeStartStory(level: Int, ngPlus: Int)
    private external fun nativeStartEndless()
    private external fun nativeNuke(): Boolean
    private external fun nativeNukeState(): FloatArray
    private external fun nativeSfx(): Int
    private external fun nativeRestart()
    private external fun nativeStats(): FloatArray
    private external fun nativeChoices(): IntArray
    private external fun nativeRerollState(): Int
    private external fun nativeReroll(adWatched: Boolean): Boolean
    private external fun nativePick(slot: Int)
    private external fun nativeTouch(x: Float, y: Float, action: Int)

    private inner class GameRenderer : Renderer {
        override fun onSurfaceCreated(gl: javax.microedition.khronos.opengles.GL10?, config: javax.microedition.khronos.egl.EGLConfig?) {
            nativeSetAssetManager(context.assets)
            nativeInit()
            buildAtlas()
        }

        override fun onSurfaceChanged(gl: javax.microedition.khronos.opengles.GL10?, width: Int, height: Int) {
            surfScale = if (this@NativeGameView.width > 0) width.toFloat() / this@NativeGameView.width else 1f
            nativeResize(width, height, resources.displayMetrics.density * surfScale)
        }

        override fun onDrawFrame(gl: javax.microedition.khronos.opengles.GL10?) {
            if (fps30) {
                val wait = lastFrameNs + 33_333_000L - 4_000_000L - System.nanoTime()
                if (wait > 0L) try { Thread.sleep(wait / 1_000_000L, (wait % 1_000_000L).toInt()) } catch (e: InterruptedException) { }
            }
            lastFrameNs = System.nanoTime()
            nativeRender()
        }
    }

    /** Packs enemy_0..13, player, boss_0..19, comp_0..11 and the rest of the sprites into one 11x11 texture (128/192/256px cells by device) so sprites batch with the shapes. */
    private fun buildAtlas() {
        try {
            val n = 11
            // The sprites are 192-384px: a 128px cell threw away most of their detail. Use the largest cell that fits the
            // GPU (256 > 192 > 128); low-RAM devices keep 128. Mipmaps below give clean minification on screen.
            val maxTex = IntArray(1).also { GLES30.glGetIntegerv(GLES30.GL_MAX_TEXTURE_SIZE, it, 0) }[0]
            val lowRam = (context.getSystemService(android.content.Context.ACTIVITY_SERVICE) as? android.app.ActivityManager)?.let { it.isLowRamDevice || it.memoryClass < 96 } ?: false
            val cell = if (lowRam) 128 else listOf(256, 192).firstOrNull { it * n <= maxTex } ?: 128
            val names = (0..13).map { "enemy_$it" } + "player" + (0..19).map { "boss_$it" } + (0..11).map { "comp_$it" } +
                listOf("default", "crimson", "frost", "emerald", "golden", "void", "inferno", "spectral").map { "skin_$it" } +
                (0..19).map { "bossorn_$it" } +
                listOf("smg", "flame", "disc", "cryo", "swarm", "rift", "rocket", "grenade", "railgun", "sniper").map { "bul_$it" } +
                listOf("en_swarm_wings", "en_orbiter_ring", "en_elite_blades") +
                (0..19).map { "sboss_$it" }
            val sheet = Bitmap.createBitmap(cell * n, cell * n, Bitmap.Config.ARGB_8888)
            val canvas = Canvas(sheet)
            val paint = Paint(Paint.FILTER_BITMAP_FLAG)
            names.forEachIndexed { i, name ->
                if (name.startsWith("enemy_") || name.startsWith("skin_") || name == "player") return@forEachIndexed  // generated by C++ (game/art)
                context.assets.open("sprites/$name.png").use { stream ->
                    val bmp = BitmapFactory.decodeStream(stream) ?: return@use
                    val x = (i % n) * cell
                    val y = (i / n) * cell
                    canvas.drawBitmap(bmp, null, Rect(x, y, x + cell, y + cell), paint)
                    bmp.recycle()
                }
            }
            // sprites drawn by C++ code (game/art) replace their PNG cells: no image decoding / no blurry rasters for them
            val buf = java.nio.ByteBuffer.allocateDirect(sheet.byteCount)
            sheet.copyPixelsToBuffer(buf); buf.rewind()
            nativeArtOverlay(buf, cell, n)
            buf.rewind(); sheet.copyPixelsFromBuffer(buf)
            val ids = IntArray(1)
            GLES30.glGenTextures(1, ids, 0)
            GLES30.glBindTexture(GLES30.GL_TEXTURE_2D, ids[0])
            GLES30.glTexParameteri(GLES30.GL_TEXTURE_2D, GLES30.GL_TEXTURE_MIN_FILTER, GLES30.GL_LINEAR_MIPMAP_LINEAR)
            GLES30.glTexParameteri(GLES30.GL_TEXTURE_2D, GLES30.GL_TEXTURE_MAG_FILTER, GLES30.GL_LINEAR)
            GLES30.glTexParameteri(GLES30.GL_TEXTURE_2D, GLES30.GL_TEXTURE_WRAP_S, GLES30.GL_CLAMP_TO_EDGE)
            GLES30.glTexParameteri(GLES30.GL_TEXTURE_2D, GLES30.GL_TEXTURE_WRAP_T, GLES30.GL_CLAMP_TO_EDGE)
            GLUtils.texImage2D(GLES30.GL_TEXTURE_2D, 0, sheet, 0)
            GLES30.glGenerateMipmap(GLES30.GL_TEXTURE_2D)
            sheet.recycle()
            nativeSetAtlas(ids[0], n)
        } catch (e: Exception) {
            nativeSetAtlas(0, 1)  // fall back to vector shapes
        }
    }

    private val skinIds = listOf("default", "crimson", "frost", "emerald", "golden", "void", "inferno", "spectral")
    fun setSkin(id: String) = try { nativeSetSkin(maxOf(0, skinIds.indexOf(id))) } catch (e: UnsatisfiedLinkError) {}
    private external fun nativeSetSkin(idx: Int)
    fun setDashAuto(on: Boolean) = try { nativeSetDashAuto(on) } catch (e: UnsatisfiedLinkError) {}
    private external fun nativeSetDashAuto(on: Boolean)
    private external fun nativeSetAtlas(tex: Int, cells: Int)
    private external fun nativeArtOverlay(buf: java.nio.ByteBuffer, cell: Int, cells: Int)
    private external fun nativeSetAssetManager(assets: android.content.res.AssetManager)
    private external fun nativeInit()
    private external fun nativeResize(width: Int, height: Int, density: Float)
    private external fun nativeRender()

    companion object {
        init {
            System.loadLibrary("neonrift")
        }
    }
}
