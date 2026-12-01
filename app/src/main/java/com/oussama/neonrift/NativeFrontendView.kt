package com.oussama.neonrift

import android.content.Context
import android.graphics.Canvas
import android.view.MotionEvent
import android.view.View

class NativeFrontendView(
    context: Context,
    languageChosen: Boolean,
    languageIndex: Int,
    private val onNativeAction: (Int, Int) -> Unit
) : View(context) {
    init {
        isFocusable = true
        nativeInit(languageChosen, languageIndex)
    }

    override fun onDraw(canvas: Canvas) {
        super.onDraw(canvas)
        // The C++ layout is authored in dp, so scale the pixel canvas by the screen density.
        val density = resources.displayMetrics.density
        canvas.save()
        canvas.scale(density, density)
        nativeDraw(canvas, width, height, density)
        canvas.restore()
        postInvalidateOnAnimation()
    }

    override fun onTouchEvent(event: MotionEvent): Boolean {
        if (event.actionMasked == MotionEvent.ACTION_UP) {
            val action = nativeTouch(event.x, event.y)
            onNativeAction(action, nativeGetLanguage())
        }
        return true
    }

    private external fun nativeInit(languageChosen: Boolean, languageIndex: Int)
    private external fun nativeDraw(canvas: Canvas, width: Int, height: Int, density: Float)
    private external fun nativeTouch(x: Float, y: Float): Int
    private external fun nativeGetLanguage(): Int

    companion object {
        init { System.loadLibrary("neonrift") }
    }
}
