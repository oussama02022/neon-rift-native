package com.oussama.neonrift

import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.RectF
import android.view.MotionEvent
import android.view.View

/** Original #autoPauseOverlay: pause icon, "Game paused — tap to resume" and one Resume button (shown after the app was in the background). */
class AutoPauseView(context: Context, private val language: String, private val onResume: () -> Unit) : View(context) {
    private val p = Paint(Paint.ANTI_ALIAS_FLAG)
    private var scale = 1f
    private var btn = RectF(); private var panel = RectF()

    override fun onDraw(c: Canvas) {
        val w = width.toFloat(); val h = height.toFloat(); scale = w / 360f; val lh = h / scale
        c.save(); c.scale(scale, scale)
        p.reset(); p.color = Color.argb(245, 5, 8, 15); c.drawRect(0f, 0f, 360f, lh, p)
        panel = RectF(10f, lh / 2f - 100f, 350f, lh / 2f + 100f)
        NeonUi.round(c, panel, 20f, Color.rgb(10, 18, 38), Color.rgb(30, 41, 59), 1.5f, p)
        NeonIcons.draw(c, "pause", 180f, panel.top + 48f, 40f, NeonUi.cyan, p)
        NeonUi.label(c, MenuStrings.t(language, "autoPause_msg"), 180f, panel.top + 104f, 15f, Color.WHITE, NeonUi.black, Paint.Align.CENTER, 0f, p)
        btn = RectF(panel.left + 40f, panel.bottom - 66f, panel.right - 40f, panel.bottom - 22f)
        NeonUi.round(c, btn, 14f, Color.rgb(9, 16, 32), NeonUi.cyan, 1.6f, p)
        NeonUi.label(c, MenuStrings.t(language, "autoPause_resume"), btn.centerX(), btn.centerY() + 5f, 14f, Color.WHITE, NeonUi.black, Paint.Align.CENTER, 0f, p)
        c.restore()
    }

    override fun onTouchEvent(e: MotionEvent): Boolean {
        if (e.actionMasked == MotionEvent.ACTION_UP) { UiSound.click(); onResume() }  // tapping anywhere resumes, like the original overlay
        return true
    }
}
