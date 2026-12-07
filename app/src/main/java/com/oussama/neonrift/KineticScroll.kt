package com.oussama.neonrift

import android.view.MotionEvent
import android.view.VelocityTracker
import android.view.View
import kotlin.math.abs
import kotlin.math.min
import kotlin.math.pow

/** Momentum (fling) scrolling for the canvas menus: feed it the touch events, it animates `scroll` after release. */
class KineticScroll(
    private val v: View,
    private val get: () -> Float,
    private val set: (Float) -> Unit,
    private val max: () -> Float,
    private val scale: () -> Float
) {
    private var vt: VelocityTracker? = null
    private var vel = 0f
    private var last = 0L
    private var running = false

    /** Call first thing in onTouchEvent; `dragged` = the view already treats this gesture as a scroll. */
    fun onTouch(e: MotionEvent, dragged: Boolean) {
        when (e.actionMasked) {
            MotionEvent.ACTION_DOWN -> { stop(); vt?.recycle(); vt = VelocityTracker.obtain(); vt?.addMovement(e) }
            MotionEvent.ACTION_MOVE -> vt?.addMovement(e)
            MotionEvent.ACTION_UP -> {
                val t = vt ?: return
                t.addMovement(e); t.computeCurrentVelocity(1000)
                val sv = -t.yVelocity / scale()
                t.recycle(); vt = null
                if (dragged && abs(sv) > 80f) { vel = sv.coerceIn(-6000f, 6000f); last = 0L; running = true; v.postOnAnimation(step) }
            }
            MotionEvent.ACTION_CANCEL -> { vt?.recycle(); vt = null }
        }
    }

    fun stop() { running = false; v.removeCallbacks(step) }

    private val step = object : Runnable {
        override fun run() {
            if (!running) return
            val now = System.nanoTime()
            val dt = if (last == 0L) 1f / 60f else min(.05f, (now - last) / 1e9f)
            last = now
            val m = max()
            var s = get() + vel * dt
            if (s < 0f || s > m) { s = s.coerceIn(0f, m); running = false }
            set(s)
            vel *= .94f.pow(dt * 60f)
            if (abs(vel) < 25f) running = false
            v.invalidate()
            if (running) v.postOnAnimation(this)
        }
    }
}
