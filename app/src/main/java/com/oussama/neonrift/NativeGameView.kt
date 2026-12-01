package com.oussama.neonrift

import android.content.Context
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.RadialGradient
import android.graphics.Shader
import android.opengl.GLES30
import android.opengl.GLUtils
import android.opengl.GLSurfaceView
import android.view.MotionEvent
import android.view.View

class NativeGameView(context: Context) : GLSurfaceView(context), View.OnTouchListener {
    /** Called on the UI thread whenever the choice or weapon state changes. */
    var onState: ((IntArray) -> Unit)? = null
    private var lastState = IntArray(0)
    /** Called on the UI thread with sound event bits (bit 8 = boss alive). */
    var onEvents: ((Int) -> Unit)? = null
    private var bossAlive = false
    private external fun nativeEvents(): Int

    fun choose(index: Int) = queueEvent { nativeChoose(index) }
    fun switchWeapon() = queueEvent { nativeSwitchWeapon() }
    fun dash() = queueEvent { nativeDash() }
    fun pause(on: Boolean) = queueEvent { nativePause(if (on) 1 else 0) }
    fun restart() = queueEvent { nativeRestart() }

    private external fun nativeState(): IntArray
    private external fun nativeChoose(index: Int)
    private external fun nativeSwitchWeapon()
    private external fun nativeDash()
    private external fun nativePause(on: Int)
    private external fun nativeRestart()

    private val gameRenderer = GameRenderer()
    private var joystickPointerId = MotionEvent.INVALID_POINTER_ID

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
        val px = density
        return JoystickGeometry(
            (left + size / 2f) * px,
            height - (bottom + size / 2f) * px,
            size * px / 2f
        )
    }

    private fun isInsideDefaultJoystick(x: Float, y: Float): Boolean {
        val joy = joystickGeometry()
        val dx = x - joy.centerX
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

    private external fun nativeTouch(x: Float, y: Float, action: Int)

    private external fun nativeSetSprites(ids: IntArray)

    /** Uploads the sprites to OpenGL: 14 enemies, the player, a generated soft glow, then 20 bosses. */
    private fun loadSprites(): IntArray {
        val names = List(14) { "enemy_$it" } + "player"
        val bitmaps = names.map { name ->
            context.assets.open("sprites/$name.png").use { BitmapFactory.decodeStream(it) }
        } + glowBitmap() + List(20) { i ->
            context.assets.open("sprites/boss_$i.png").use { BitmapFactory.decodeStream(it) }
        }
        val extra = bitmaps + starBitmap() + whiteBitmap()
        val ids = IntArray(extra.size)
        GLES30.glGenTextures(ids.size, ids, 0)
        extra.forEachIndexed { i, bitmap ->
            GLES30.glBindTexture(GLES30.GL_TEXTURE_2D, ids[i])
            GLES30.glTexParameteri(GLES30.GL_TEXTURE_2D, GLES30.GL_TEXTURE_MIN_FILTER, GLES30.GL_LINEAR)
            GLES30.glTexParameteri(GLES30.GL_TEXTURE_2D, GLES30.GL_TEXTURE_MAG_FILTER, GLES30.GL_LINEAR)
            GLES30.glTexParameteri(GLES30.GL_TEXTURE_2D, GLES30.GL_TEXTURE_WRAP_S, GLES30.GL_CLAMP_TO_EDGE)
            GLES30.glTexParameteri(GLES30.GL_TEXTURE_2D, GLES30.GL_TEXTURE_WRAP_T, GLES30.GL_CLAMP_TO_EDGE)
            GLUtils.texImage2D(GLES30.GL_TEXTURE_2D, 0, bitmap, 0)
            bitmap.recycle()
        }
        return ids
    }

    /** Four-pointed sparkle like the stars in the original backdrop. */
    private fun starBitmap(): Bitmap {
        val size = 64
        val bitmap = Bitmap.createBitmap(size, size, Bitmap.Config.ARGB_8888)
        val canvas = Canvas(bitmap)
        val paint = Paint(Paint.ANTI_ALIAS_FLAG).apply { color = Color.WHITE }
        val c = size / 2f
        val path = android.graphics.Path().apply {
            moveTo(c, 0f); quadTo(c, c, size.toFloat(), c); quadTo(c, c, c, size.toFloat()); quadTo(c, c, 0f, c); quadTo(c, c, c, 0f); close()
        }
        canvas.drawPath(path, paint)
        paint.shader = RadialGradient(c, c, 10f, Color.WHITE, Color.TRANSPARENT, Shader.TileMode.CLAMP)
        canvas.drawCircle(c, c, 10f, paint)
        return bitmap
    }

    private fun whiteBitmap(): Bitmap = Bitmap.createBitmap(4, 4, Bitmap.Config.ARGB_8888).also { it.eraseColor(Color.WHITE) }

    private fun glowBitmap(): Bitmap {
        val bitmap = Bitmap.createBitmap(64, 64, Bitmap.Config.ARGB_8888)
        val paint = Paint().apply {
            shader = RadialGradient(32f, 32f, 32f,
                intArrayOf(Color.WHITE, Color.argb(90, 255, 255, 255), Color.TRANSPARENT),
                floatArrayOf(0f, .35f, 1f), Shader.TileMode.CLAMP)
        }
        Canvas(bitmap).drawCircle(32f, 32f, 32f, paint)
        return bitmap
    }

    private inner class GameRenderer : Renderer {
        override fun onSurfaceCreated(gl: javax.microedition.khronos.opengles.GL10?, config: javax.microedition.khronos.egl.EGLConfig?) {
            nativeInit()
            nativeSetSprites(loadSprites())
        }

        override fun onSurfaceChanged(gl: javax.microedition.khronos.opengles.GL10?, width: Int, height: Int) {
            nativeResize(width, height, resources.displayMetrics.density)
        }

        override fun onDrawFrame(gl: javax.microedition.khronos.opengles.GL10?) {
            nativeRender()
            val events = nativeEvents()
            val boss = events and 256 != 0
            if (events and 255 != 0 || boss != bossAlive) {
                bossAlive = boss
                post { onEvents?.invoke(events) }
            }
            val state = nativeState()
            if (!state.contentEquals(lastState)) {
                lastState = state
                post { onState?.invoke(state) }
            }
        }
    }

    private external fun nativeInit()
    private external fun nativeResize(width: Int, height: Int, density: Float)
    private external fun nativeRender()

    companion object {
        init {
            System.loadLibrary("neonrift")
        }
    }
}
