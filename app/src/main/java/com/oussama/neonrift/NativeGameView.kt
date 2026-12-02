package com.oussama.neonrift

import android.content.Context
import android.opengl.GLSurfaceView
import android.view.MotionEvent
import android.view.View

class NativeGameView(context: Context) : GLSurfaceView(context), View.OnTouchListener {
    private val gameRenderer = GameRenderer()
    private var joystickPointerId = MotionEvent.INVALID_POINTER_ID
    private var settingsMode = false

    init {
        setEGLContextClientVersion(3)
        preserveEGLContextOnPause = true
        setRenderer(gameRenderer)
        renderMode = RENDERMODE_CONTINUOUSLY
        setOnTouchListener(this)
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
        return JoystickGeometry(
            (left + size / 2f) * density,
            height - (bottom + size / 2f) * density,
            size * density / 2f
        )
    }

    private fun isInsideDefaultJoystick(x: Float, y: Float): Boolean {
        val joy = joystickGeometry()
        val dx = x - joy.centerX
        val dy = y - joy.centerY
        return dx * dx + dy * dy <= joy.radius * joy.radius
    }

    override fun onTouch(view: View?, event: MotionEvent): Boolean {
        if (settingsMode) {
            val index = event.actionIndex.coerceIn(0, event.pointerCount - 1)
            val action = when (event.actionMasked) {
                MotionEvent.ACTION_DOWN, MotionEvent.ACTION_POINTER_DOWN -> 0
                MotionEvent.ACTION_MOVE -> 1
                MotionEvent.ACTION_UP, MotionEvent.ACTION_POINTER_UP, MotionEvent.ACTION_CANCEL -> 2
                else -> -1
            }
            if (action >= 0) {
                val x = event.getX(index)
                val y = event.getY(index)
                queueEvent { nativeTouch(x, y, action) }
            }
            return true
        }

        when (event.actionMasked) {
            MotionEvent.ACTION_DOWN, MotionEvent.ACTION_POINTER_DOWN -> {
                if (joystickPointerId == MotionEvent.INVALID_POINTER_ID) {
                    val index = event.actionIndex
                    val x = event.getX(index)
                    val y = event.getY(index)
                    if (isInsideDefaultJoystick(x, y)) {
                        joystickPointerId = event.getPointerId(index)
                        queueEvent { nativeTouch(x, y, 0) }
                    }
                }
            }
            MotionEvent.ACTION_MOVE -> {
                if (joystickPointerId != MotionEvent.INVALID_POINTER_ID) {
                    val index = event.findPointerIndex(joystickPointerId)
                    if (index >= 0) {
                        val x = event.getX(index)
                        val y = event.getY(index)
                        queueEvent { nativeTouch(x, y, 1) }
                    }
                }
            }
            MotionEvent.ACTION_UP, MotionEvent.ACTION_POINTER_UP -> {
                val index = event.actionIndex
                if (event.getPointerId(index) == joystickPointerId) {
                    joystickPointerId = MotionEvent.INVALID_POINTER_ID
                    queueEvent { nativeTouch(event.getX(index), event.getY(index), 2) }
                }
            }
            MotionEvent.ACTION_CANCEL -> {
                joystickPointerId = MotionEvent.INVALID_POINTER_ID
                queueEvent { nativeTouch(0f, 0f, 2) }
            }
        }
        return true
    }

    fun openSettings() {
        settingsMode = true
        queueEvent { nativeOpenSettings() }
    }

    fun closeSettings() {
        settingsMode = false
        queueEvent { nativeCloseSettings() }
    }

    fun restart() = nativeRestart()
    /** Sound bits since last call; bit 8 set while a boss is alive. */
    fun sfx(): Int = nativeSfx()
    /** [level, xp, xpNext, wave, hp, maxHp, levelUpPending, gameOver, kills] */
    fun stats(): FloatArray = nativeStats()
    /** Pairs of (upgradeId, currentLevel); empty if no level-up is pending. */
    fun choices(): IntArray = nativeChoices()
    fun pick(slot: Int) = nativePick(slot)

    private external fun nativeOpenSettings()
    private external fun nativeCloseSettings()
    private external fun nativeSfx(): Int
    private external fun nativeRestart()
    private external fun nativeStats(): FloatArray
    private external fun nativeChoices(): IntArray
    private external fun nativePick(slot: Int)
    private external fun nativeTouch(x: Float, y: Float, action: Int)

    /** Packs the original sprites into one 7x7 atlas (192px cells): 0-17 enemies, 18 player, 19-38 bosses. */
    private fun buildAtlas(): Int {
        val cell = 192
        val atlas = android.graphics.Bitmap.createBitmap(
            cell * 7, cell * 7, android.graphics.Bitmap.Config.ARGB_8888
        )
        val canvas = android.graphics.Canvas(atlas)
        val paint = android.graphics.Paint(
            android.graphics.Paint.FILTER_BITMAP_FLAG or android.graphics.Paint.ANTI_ALIAS_FLAG
        )
        val names = (0..17).map { "enemy_$it" } + "player" + (0..19).map { "boss_$it" }
        names.forEachIndexed { i, name ->
            try {
                context.assets.open("sprites/$name.png").use { stream ->
                    val bitmap = android.graphics.BitmapFactory.decodeStream(stream)
                    val dst = android.graphics.Rect(
                        (i % 7) * cell, (i / 7) * cell,
                        (i % 7 + 1) * cell, (i / 7 + 1) * cell
                    )
                    canvas.drawBitmap(bitmap, null, dst, paint)
                    bitmap.recycle()
                }
            } catch (_: Exception) {
                // Missing optional sprite keeps its atlas cell transparent.
            }
        }
        val ids = IntArray(1)
        android.opengl.GLES30.glGenTextures(1, ids, 0)
        android.opengl.GLES30.glBindTexture(android.opengl.GLES30.GL_TEXTURE_2D, ids[0])
        android.opengl.GLES30.glTexParameteri(
            android.opengl.GLES30.GL_TEXTURE_2D,
            android.opengl.GLES30.GL_TEXTURE_MIN_FILTER,
            android.opengl.GLES30.GL_LINEAR
        )
        android.opengl.GLES30.glTexParameteri(
            android.opengl.GLES30.GL_TEXTURE_2D,
            android.opengl.GLES30.GL_TEXTURE_MAG_FILTER,
            android.opengl.GLES30.GL_LINEAR
        )
        android.opengl.GLES30.glTexParameteri(
            android.opengl.GLES30.GL_TEXTURE_2D,
            android.opengl.GLES30.GL_TEXTURE_WRAP_S,
            android.opengl.GLES30.GL_CLAMP_TO_EDGE
        )
        android.opengl.GLES30.glTexParameteri(
            android.opengl.GLES30.GL_TEXTURE_2D,
            android.opengl.GLES30.GL_TEXTURE_WRAP_T,
            android.opengl.GLES30.GL_CLAMP_TO_EDGE
        )
        android.opengl.GLUtils.texImage2D(android.opengl.GLES30.GL_TEXTURE_2D, 0, atlas, 0)
        atlas.recycle()
        return ids[0]
    }

    private inner class GameRenderer : GLSurfaceView.Renderer {
        override fun onSurfaceCreated(
            gl: javax.microedition.khronos.opengles.GL10?,
            config: javax.microedition.khronos.egl.EGLConfig?
        ) {
            nativeInit()
            nativeSetAtlas(buildAtlas())
        }

        override fun onSurfaceChanged(
            gl: javax.microedition.khronos.opengles.GL10?,
            width: Int,
            height: Int
        ) {
            nativeResize(width, height, resources.displayMetrics.density)
        }

        override fun onDrawFrame(gl: javax.microedition.khronos.opengles.GL10?) {
            nativeRender()
        }
    }

    private external fun nativeInit()
    private external fun nativeSetAtlas(tex: Int)
    private external fun nativeResize(width: Int, height: Int, density: Float)
    private external fun nativeRender()

    companion object {
        init {
            System.loadLibrary("neonrift")
        }
    }
}
