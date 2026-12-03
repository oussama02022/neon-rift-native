package com.oussama.neonrift

import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint

/** Native counterpart of js/core/emojiIcons.js: every emoji shown in the UI is drawn as the matching neon SVG icon (same colours), falling back to the emoji glyph. */
object EmojiIcons {
    private const val DEFAULT = "#d9f4ff"

    fun draw(c: Canvas, text: String, cx: Float, cy: Float, size: Float, p: Paint, tint: Int? = null) {
        val clean = text.replace("️", "")
        val cp = if (clean.isEmpty()) 0 else clean.codePointAt(0)
        val hit = NeonIconAll.emoji[cp]
        if (hit != null) {
            val col = tint ?: Color.parseColor(hit.second ?: DEFAULT)
            NeonIcons.draw(c, hit.first, cx, cy, size, col, p)
        } else {
            p.reset(); p.isAntiAlias = true; p.textSize = size * .86f; p.textAlign = Paint.Align.CENTER; p.color = tint ?: Color.WHITE
            c.drawText(text, cx, cy + size * .3f, p)
        }
    }
}
