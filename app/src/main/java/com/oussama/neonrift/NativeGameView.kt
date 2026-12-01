package com.oussama.neonrift

import android.content.Context
import android.opengl.GLSurfaceView
import android.view.MotionEvent
import android.view.View

class NativeGameView(context: Context) : GLSurfaceView(context), View.OnTouchListener {
    private val gameRenderer = GameRenderer()
    private var joystickPointerId = MotionEvent.INVALID_POINTER_ID

    init {
        setEGLContextClientVersion(3)
        preserveEGLContextOnPause = true
        setRenderer(gameRenderer)
        renderMode = RENDERMODE_CONTINUOUSLY
        setOnTouchListener(this)
    }

    private fun isInsideDefaultJoystick(x: Float, y: Float): Boolean {
        val portrait = width.toFloat() / height.coerceAtLeast(1) < 1f
        val centerX = if (portrait) 88f else 71f
        val centerY = height - if (portrait) 94f else 71f
        val radius = if (portrait) 70f else 55f
        val dx = x - centerX
        val dy = y - centerY
        return dx * dx + dy * dy <= radius * radius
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

    private inner class GameRenderer : Renderer {
        override fun onSurfaceCreated(gl: javax.microedition.khronos.opengles.GL10?, config: javax.microedition.khronos.egl.EGLConfig?) {
            nativeInit()
        }

        override fun onSurfaceChanged(gl: javax.microedition.khronos.opengles.GL10?, width: Int, height: Int) {
            nativeResize(width, height)
        }

        override fun onDrawFrame(gl: javax.microedition.khronos.opengles.GL10?) {
            nativeRender()
        }
    }

    private external fun nativeInit()
    private external fun nativeResize(width: Int, height: Int)
    private external fun nativeRender()

    companion object {
        init {
            System.loadLibrary("neonrift")
        }
    }
}
