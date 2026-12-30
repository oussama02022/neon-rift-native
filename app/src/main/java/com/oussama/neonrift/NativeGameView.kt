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
        try { nativeNewRun() } catch (e: UnsatisfiedLinkError) { }  // a new view = a new run: the first nativeInit may start endless again, a later context re-creation may not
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
    fun applyControls() {
        controlMode = when (SettingsStore.str(context, "controlType")) { "direct-touch" -> 1; "joystick-dynamic" -> 2; else -> 0 }
        joyRight = SettingsStore.str(context, "joyPos") == "right"
        val sens = SettingsStore.int(context, "directSensitivity") / 100f
        uiScale = SettingsStore.int(context, "buttonsSize").coerceIn(60, 150) / 100f
        queueEvent { try { nativeSetControls(controlMode, joyRight, sens); nativeSetUiScale(uiScale) } catch (e: UnsatisfiedLinkError) { } }
    }
    private var controlMode = 0
    private var joyRight = false
    /** surface pixels / view pixels (1 = full device resolution). */
    @Volatile private var surfScale = 1f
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
    fun synergyFound(): Int = try { nativeSynergyFound() } catch (e: UnsatisfiedLinkError) { 0 }
    private external fun nativeSynergyFound(): Int
    fun synergyCounts(): IntArray? = try { nativeSynergyCounts() } catch (e: UnsatisfiedLinkError) { null }
    private external fun nativeSynergyCounts(): IntArray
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
    private external fun nativeNewRun()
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
            buildAtlas(); buildBossAtlas(); buildLitAtlas()
        }

        override fun onSurfaceChanged(gl: javax.microedition.khronos.opengles.GL10?, width: Int, height: Int) {
            surfScale = if (this@NativeGameView.width > 0) width.toFloat() / this@NativeGameView.width else 1f
            nativeResize(width, height, resources.displayMetrics.density * surfScale)
        }

        override fun onDrawFrame(gl: javax.microedition.khronos.opengles.GL10?) {
            nativeRender()
        }
    }

    /** Packs enemy_0..13, player, boss_0..19, comp_0..11 and the rest of the sprites into one 11x11 texture (128/192/256px cells by device) so sprites batch with the shapes. */
    private fun buildAtlas() {
        try {
            val n = 12  // owner 80: 144 cells (108..141 = designed enemy sprites en2_<type>)
            // The sprites are 192-384px: a 128px cell threw away most of their detail. Use the largest cell that fits the
            // GPU (256 > 192 > 128); low-RAM devices keep 128. Mipmaps below give clean minification on screen.
            val maxTex = IntArray(1).also { GLES30.glGetIntegerv(GLES30.GL_MAX_TEXTURE_SIZE, it, 0) }[0]
            // owner: the game must run on 2 GB phones. The atlas is held 3x while it is built (bitmap + direct buffer + GL copy), so its cell size
            // follows the device RAM: <= 1.6 GB (or a Go / low-RAM device) 128 px (about 28 MB peak), <= 3.3 GB 192 px (about 64 MB peak), else 256 px (about 113 MB).
            val am = context.getSystemService(android.content.Context.ACTIVITY_SERVICE) as? android.app.ActivityManager
            val totalMb = am?.let { val mi = android.app.ActivityManager.MemoryInfo(); it.getMemoryInfo(mi); mi.totalMem / 1048576L } ?: 4096L
            val lowRam = am?.let { it.isLowRamDevice || it.memoryClass < 96 } ?: false
            val cell = when {
                lowRam || totalMb <= 1600 -> 128
                totalMb <= 3300 -> if (192 * n <= maxTex) 192 else 128
                else -> listOf(256, 192).firstOrNull { it * n <= maxTex } ?: 128
            }
            val names = (0..13).map { "enemy_$it" } + "player" + (0..19).map { "boss_$it" } + (0..11).map { "comp_$it" } +
                listOf("default", "crimson", "frost", "emerald", "golden", "void", "inferno", "spectral").map { "skin_$it" } +
                (0..19).map { "bossorn_$it" } +
                listOf("smg", "flame", "disc", "cryo", "swarm", "rift", "rocket", "grenade", "railgun", "sniper").map { "bul_$it" } +
                listOf("en_swarm_wings", "en_orbiter_ring", "en_elite_blades") +
                (0..19).map { "sboss_$it" } +
                (0..34).map { "en2_$it" }
            val sheet = Bitmap.createBitmap(cell * n, cell * n, Bitmap.Config.ARGB_8888)
            val canvas = Canvas(sheet)
            val paint = Paint(Paint.FILTER_BITMAP_FLAG)
            names.forEachIndexed { i, name ->
                if (name.startsWith("enemy_") || name == "player") return@forEachIndexed  // generated by C++ (game/art)
                try {
                    context.assets.open("sprites/$name.png").use { stream ->
                        val bmp = BitmapFactory.decodeStream(stream) ?: return@use
                        val x = (i % n) * cell
                        val y = (i / n) * cell
                        canvas.drawBitmap(bmp, null, Rect(x, y, x + cell, y + cell), paint)
                        bmp.recycle()
                    }
                } catch (e: java.io.IOException) { if (!name.startsWith("en2_")) throw e }  // en2_* only exist for the enemies that have designed art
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

    /** High-resolution boss art: bosshi_<id> (body) and bossornhi_<id> (detached layer) are 512 px renders packed into a 4x4 texture
     *  (cells 0..7 bodies, 8..15 layers) that the renderer samples instead of the 128-256 px cells of the main atlas. Skipped on low-RAM devices
     *  (about 32 MB peak); bosses without a hi-res file keep using the main atlas. */
    private fun buildBossAtlas() {
        try {
            val am = context.getSystemService(android.content.Context.ACTIVITY_SERVICE) as? android.app.ActivityManager
            val totalMb = am?.let { val mi = android.app.ActivityManager.MemoryInfo(); it.getMemoryInfo(mi); mi.totalMem / 1048576L } ?: 4096L
            val lowRam = am?.let { it.isLowRamDevice || it.memoryClass < 96 } ?: false
            val maxTex = IntArray(1).also { GLES30.glGetIntegerv(GLES30.GL_MAX_TEXTURE_SIZE, it, 0) }[0]
            if (lowRam || totalMb <= 1600 || maxTex < 2048) { nativeSetBossAtlas(0, 1, 0); return }
            val n = 4; val cell = 512
            val sheet = Bitmap.createBitmap(cell * n, cell * n, Bitmap.Config.ARGB_8888)
            val canvas = Canvas(sheet); val paint = Paint(Paint.FILTER_BITMAP_FLAG)
            var mask = 0
            for (i in 0 until 16) {
                val name = if (i < 8) "bosshi_$i" else "bossornhi_${i - 8}"
                try {
                    context.assets.open("sprites/$name.png").use { st ->
                        val bmp = BitmapFactory.decodeStream(st) ?: return@use
                        val x = (i % n) * cell; val y = (i / n) * cell
                        canvas.drawBitmap(bmp, null, Rect(x, y, x + cell, y + cell), paint)
                        bmp.recycle(); mask = mask or (1 shl i)
                    }
                } catch (e: java.io.IOException) { /* this boss has no hi-res render */ }
            }
            if (mask == 0) { sheet.recycle(); nativeSetBossAtlas(0, 1, 0); return }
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
            nativeSetBossAtlas(ids[0], n, mask)
        } catch (e: Throwable) {
            try { nativeSetBossAtlas(0, 1, 0) } catch (e2: Throwable) {}
        }
    }

    /** visual-25d: -1 = by device class (high >3.3 GB RAM, medium >1.6 GB, else legacy art), 0 legacy, 1 medium, 2 high. */
    var litQualityOverride = -1
    private val litAssets = listOf("ship_default", "enemy_tank", "floor_deck", "floor_prelit")  // row order = Renderer::LitAsset

    /** Lit-sprite atlas: 3 columns (albedo | normal | emissive) x one row per asset, 512 px cells, straight (non-premultiplied) RGBA. */
    private fun buildLitAtlas() {
        try {
            val am = context.getSystemService(android.content.Context.ACTIVITY_SERVICE) as? android.app.ActivityManager
            val totalMb = am?.let { val mi = android.app.ActivityManager.MemoryInfo(); it.getMemoryInfo(mi); mi.totalMem / 1048576L } ?: 4096L
            val lowRam = am?.let { it.isLowRamDevice || it.memoryClass < 96 } ?: false
            val maxTex = IntArray(1).also { GLES30.glGetIntegerv(GLES30.GL_MAX_TEXTURE_SIZE, it, 0) }[0]
            var q = if (lowRam || totalMb <= 1600 || maxTex < 2048) 0 else if (totalMb <= 3300) 1 else 2
            if (litQualityOverride >= 0) q = litQualityOverride
            if (q == 0) { nativeSetLitAtlas(0, 1, 0); return }
            val cell = 512; val rows = litAssets.size
            val ids = IntArray(1)
            GLES30.glGenTextures(1, ids, 0)
            GLES30.glBindTexture(GLES30.GL_TEXTURE_2D, ids[0])
            GLES30.glTexParameteri(GLES30.GL_TEXTURE_2D, GLES30.GL_TEXTURE_MIN_FILTER, GLES30.GL_LINEAR_MIPMAP_LINEAR)
            GLES30.glTexParameteri(GLES30.GL_TEXTURE_2D, GLES30.GL_TEXTURE_MAG_FILTER, GLES30.GL_LINEAR)
            GLES30.glTexParameteri(GLES30.GL_TEXTURE_2D, GLES30.GL_TEXTURE_WRAP_S, GLES30.GL_CLAMP_TO_EDGE)
            GLES30.glTexParameteri(GLES30.GL_TEXTURE_2D, GLES30.GL_TEXTURE_WRAP_T, GLES30.GL_CLAMP_TO_EDGE)
            GLES30.glTexImage2D(GLES30.GL_TEXTURE_2D, 0, GLES30.GL_RGBA, cell * 3, cell * rows, 0, GLES30.GL_RGBA, GLES30.GL_UNSIGNED_BYTE, null)
            val buf = java.nio.ByteBuffer.allocateDirect(cell * cell * 4).order(java.nio.ByteOrder.nativeOrder())
            val opts = BitmapFactory.Options().apply { inPremultiplied = false }  // normals / albedo must stay straight RGBA
            GLES30.glPixelStorei(GLES30.GL_UNPACK_ALIGNMENT, 4)
            for ((r, name) in litAssets.withIndex()) for ((c, k) in listOf("a", "n", "e").withIndex()) {
                try { context.assets.open("lit25/${name}_$k.png").use { st ->
                    val bmp = BitmapFactory.decodeStream(st, null, opts) ?: return@use
                    if (bmp.width != cell || bmp.height != cell) { bmp.recycle(); return@use }
                    buf.clear(); bmp.copyPixelsToBuffer(buf); buf.position(0)
                    GLES30.glTexSubImage2D(GLES30.GL_TEXTURE_2D, 0, c * cell, r * cell, cell, cell, GLES30.GL_RGBA, GLES30.GL_UNSIGNED_BYTE, buf)
                    bmp.recycle()
                } } catch (e: java.io.IOException) { /* floor_prelit has only the albedo column */ }
            }
            GLES30.glGenerateMipmap(GLES30.GL_TEXTURE_2D)
            nativeSetLitAtlas(ids[0], rows, q)
        } catch (e: Throwable) {
            try { nativeSetLitAtlas(0, 1, 0) } catch (e2: Throwable) {}
        }
    }

    private val skinIds = listOf("default", "crimson", "frost", "emerald", "golden", "void", "inferno", "spectral")
    fun setSkin(id: String) = try { nativeSetSkin(maxOf(0, skinIds.indexOf(id))) } catch (e: UnsatisfiedLinkError) {}
    private external fun nativeSetSkin(idx: Int)
    fun setSynergies(on: Boolean) = try { nativeSetSynergies(on) } catch (e: UnsatisfiedLinkError) {}
    private external fun nativeSetSynergies(on: Boolean)
    fun setShake(k: Float) = try { nativeSetShake(k) } catch (e: UnsatisfiedLinkError) {}
    private external fun nativeSetShake(k: Float)
    fun setDashAuto(on: Boolean) = try { nativeSetDashAuto(on) } catch (e: UnsatisfiedLinkError) {}
    private external fun nativeSetDashAuto(on: Boolean)
    private external fun nativeSetAtlas(tex: Int, cells: Int)
    private external fun nativeSetLitAtlas(tex: Int, rows: Int, quality: Int)
    private external fun nativeSetBossAtlas(tex: Int, cells: Int, mask: Int)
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
