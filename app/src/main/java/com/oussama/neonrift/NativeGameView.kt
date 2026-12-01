package com.oussama.neonrift

import android.content.Context
import android.opengl.GLSurfaceView
import android.view.MotionEvent
import android.view.View

class NativeGameView(context: Context) : GLSurfaceView(context), View.OnTouchListener {
    private val gameRenderer = GameRenderer()

    init {
        setEGLContextClientVersion(3)
        preserveEGLContextOnPause = true
        setRenderer(gameRenderer)
        renderMode = RENDERMODE_CONTINUOUSLY
        setOnTouchListener(this)
    }

    override fun onTouch(view: View?, event: MotionEvent): Boolean {
        val action = when (event.actionMasked) {
            MotionEvent.ACTION_DOWN -> 0
            MotionEvent.ACTION_MOVE -> 1
            MotionEvent.ACTION_UP -> 2
            MotionEvent.ACTION_CANCEL -> 3
            else -> return true
        }
        val x = event.x / width.coerceAtLeast(1)
        val y = event.y / height.coerceAtLeast(1)
        queueEvent { nativeTouch(x, y, action) }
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
