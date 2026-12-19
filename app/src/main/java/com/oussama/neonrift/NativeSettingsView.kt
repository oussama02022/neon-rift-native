package com.oussama.neonrift

import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.LinearGradient
import android.graphics.Paint
import android.graphics.RectF
import android.graphics.Shader
import android.view.MotionEvent
import android.view.View
import kotlin.math.abs
import kotlin.math.max
import kotlin.math.min
import kotlin.math.roundToInt

/**
 * Native reproduction of the original #settings panel (index.html + main-ui.css): header with close button,
 * three tabs (Sound / Controls / General; graphics was removed by the owner) laid out as grouped cards like the original screenshots.
 * Values live in [SettingsStore]; [onChanged] fires after every change so callers can apply them.
 */
class NativeSettingsView(
    context: Context,
    private var language: String,
    private val onChanged: (String) -> Unit,
    private val onLanguage: () -> Unit,
    private val onClose: () -> Unit,
    private val showLanguage: Boolean = true
) : View(context) {

    private val tabs = listOf("sound", "controls", "general")
    private var tab = 0
    private val fallback = mapOf("dash_title" to "Auto Dash", "closeBtn" to "Close")
    private var devices: ControlsDevices? = null

    private val density = resources.displayMetrics.density
    private val p = Paint(Paint.ANTI_ALIAS_FLAG)
    private val rtl get() = language == "ar"
    private var scale = 1f; private var lh = 780f
    private var scroll = 0f; private var maxScroll = 0f
    private val kin = KineticScroll(this, { scroll }, { scroll = it }, { maxScroll }, { scale })
    // kinds: 0 close, 1 tab, 2 toggle(ref=key), 3 set string (ref=key, extra=value), 4 slider, 5 language, 6 device chip, 7 cycle joystick side
    private class Hit(val r: RectF, val kind: Int, val ref: Any?, val extra: String = "")
    private class Sl(val key: String, val min: Int, val max: Int, val step: Int)
    private val hits = ArrayList<Hit>()
    private var downX = 0f; private var downY = 0f; private var moved = false
    private var dragSlider: Hit? = null; private var startScroll = 0f

    private fun s(k: String): String { val v = MenuStrings.t(language, k); if (v != k) return v; val e = ExtraSettingsStrings.t(language, k); return if (e != k) e else fallback[k] ?: k }
    fun setTab(i: Int) { tab = i; scroll = 0f; invalidate() }
    fun setLanguage(code: String) { language = code; devices = null; invalidate() }

    private fun txt(c: Canvas, t: String, x: Float, y: Float, size: Float, col: Int, tf: android.graphics.Typeface, al: Paint.Align, sp: Float = 0f) {
        p.reset(); p.isAntiAlias = true; p.color = col; p.textSize = size; p.typeface = tf; p.textAlign = al; p.letterSpacing = sp; c.drawText(t, x, y, p)
    }
    private fun mx(l: Float, w: Float, cl: Float, cr: Float) = if (rtl) cl + cr - l - w else l
    private fun al(left: Boolean) = if (left != rtl) Paint.Align.LEFT else Paint.Align.RIGHT
    private val sepCol = Color.argb(20, 255, 255, 255)
    private val cl = 22f; private val cr = 338f

    override fun onDraw(c: Canvas) {
        hits.clear()
        val w = width.toFloat(); val h = height.toFloat()
        scale = w / 360f; lh = h / scale
        c.save(); c.scale(scale, scale)
        p.reset(); p.shader = LinearGradient(0f, 0f, 0f, lh, Color.rgb(1, 3, 5), Color.rgb(6, 9, 16), Shader.TileMode.CLAMP); c.drawRect(0f, 0f, 360f, lh, p)

        // header: the close button sits on the reading-start side (right in Arabic) like the original
        val cx0 = if (rtl) 307f else 10f
        val close = RectF(cx0, 13f, cx0 + 43f, 56f); hits.add(Hit(close, 0, null))
        NeonUi.round(c, close, 21.5f, Color.rgb(6, 9, 16), NeonUi.border, 1.5f, p)
        p.reset(); p.isAntiAlias = true; p.style = Paint.Style.STROKE; p.strokeWidth = 2.2f; p.strokeCap = Paint.Cap.ROUND; p.color = NeonUi.slate
        val ccx = close.centerX(); c.drawLine(ccx - 7.5f, 27f, ccx + 7.5f, 42f, p); c.drawLine(ccx + 7.5f, 27f, ccx - 7.5f, 42f, p)
        txt(c, s("settings"), 180f, 40f, 19f, NeonUi.cyan, NeonUi.black, Paint.Align.CENTER, .08f)
        p.reset(); p.color = NeonUi.cyan; c.drawRoundRect(RectF(165f, 47f, 195f, 49f), 1f, 1f, p)

        // fixed back button under the panel
        val backR = RectF(10f, lh - 58f, 350f, lh - 12f); hits.add(Hit(backR, 0, null))
        NeonUi.round(c, backR, 16f, Color.rgb(6, 9, 16), Color.rgb(18, 31, 43), 1.4f, p)
        txt(c, s("backToMenu"), backR.centerX(), backR.centerY() + 5f, 14.5f, NeonUi.text, NeonUi.black, Paint.Align.CENTER)

        // panel with a glowing top line
        val panel = RectF(10f, 69f, 350f, backR.top - 10f)
        NeonUi.round(c, panel, 22f, Color.rgb(6, 9, 16), NeonUi.border, 1.5f, p)
        p.reset(); p.isAntiAlias = true; p.strokeWidth = 2f
        p.shader = LinearGradient(40f, 0f, 320f, 0f, intArrayOf(Color.TRANSPARENT, NeonUi.cyan and 0x00FFFFFF or 0xAA000000.toInt(), Color.TRANSPARENT), null, Shader.TileMode.CLAMP)
        c.drawLine(40f, 70f, 320f, 70f, p)

        // content (clipped & scrollable) below the fixed tab row
        val top = 69f + 66f
        val clip = RectF(10f, top, 350f, panel.bottom - 4f)
        c.save(); c.clipRect(clip)
        var y = top + 6f - scroll
        val ctl = SettingsStore.str(context, "controlType").ifEmpty { "joystick-dynamic" }

        var cardTop = 0f
        fun begin(title: String, icon: String) {
            cardTop = y
            NeonIcons.draw(c, icon, if (rtl) cr - 24f else cl + 24f, y + 24f, 16f, NeonUi.cyan, p)
            txt(c, title, if (rtl) cr - 42f else cl + 42f, y + 29f, 13f, NeonUi.cyan, NeonUi.black, al(true), .1f)
            p.reset(); p.color = Color.argb(40, 82, 247, 255); c.drawRect(cl + 12f, y + 42f, cr - 12f, y + 43f, p)
            y += 48f
        }
        fun end() {
            y += 6f
            NeonUi.round(c, RectF(cl, cardTop, cr, y), 18f, Color.argb(10, 255, 255, 255), Color.argb(46, 82, 247, 255), 1.2f, p)
            y += 12f
        }
        fun sep() { p.reset(); p.color = sepCol; c.drawRect(cl + 14f, y, cr - 14f, y + 1f, p) }
        fun wrap(t: String, size: Float, col: Int, x0: Float, maxW: Float) {
            p.reset(); p.textSize = size; p.typeface = NeonUi.bold
            var line = ""; var ly = y + 12f
            for (word in t.split(" ")) {
                val n = if (line.isEmpty()) word else "$line $word"
                if (p.measureText(n) > maxW && line.isNotEmpty()) { txt(c, line, x0, ly, size, col, NeonUi.bold, al(true)); ly += size + 5f; line = word; p.reset(); p.textSize = size; p.typeface = NeonUi.bold } else line = n
            }
            if (line.isNotEmpty()) { txt(c, line, x0, ly, size, col, NeonUi.bold, al(true)); ly += size + 5f }
            y = ly + 2f
        }
        val lx = if (rtl) cr - 16f else cl + 16f
        fun hint(t: String, indent: Float = 0f) { wrap(t, 11.5f, Color.rgb(120, 136, 160), if (rtl) cr - 16f - indent else cl + 16f + indent, cr - cl - 32f - indent) }
        fun toggle(key: String, label: String, indent: Boolean = false, last: Boolean = false) {
            val on = SettingsStore.bool(context, key)
            val ind = if (indent) 12f else 0f
            val x0 = cl + 14f + ind; val x1 = cr - 14f - ind; val rh = 46f
            if (indent) {
                NeonUi.round(c, RectF(cl + 14f, y + 2f, cr - 14f, y + rh), 12f, Color.argb(10, 255, 255, 255), Color.argb(30, 82, 247, 255), 1f, p)
            }
            txt(c, s(label), if (rtl) x1 - 4f else x0 + 4f, y + 29f, if (indent) 13.5f else 15f, if (indent) Color.rgb(203, 213, 225) else NeonUi.text, NeonUi.bold, al(true))
            val trL = if (rtl) x0 + 6f else x1 - 6f - 48f
            val tr = RectF(trL, y + 11f, trL + 48f, y + 35f); hits.add(Hit(RectF(cl, y, cr, y + rh), 2, key))
            NeonUi.round(c, tr, 12f, if (on) Color.rgb(14, 50, 58) else Color.rgb(8, 11, 17), if (on) Color.rgb(38, 110, 120) else Color.rgb(24, 31, 43), 1.2f, p)
            val kx = if (on) tr.right - 13f else tr.left + 13f
            p.reset(); p.isAntiAlias = true; p.color = if (on) NeonUi.cyan else Color.rgb(100, 116, 139)
            if (on) p.setShadowLayer(8f, 0f, 0f, NeonUi.cyan); c.drawCircle(kx, tr.centerY(), 9f, p)
            y += rh; if (!indent && !last) sep()
        }
        fun segRow(key: String, label: String?, opts: List<Pair<String, String>>) {
            if (label != null) { txt(c, s(label), lx, y + 26f, 15f, NeonUi.text, NeonUi.bold, al(true)); y += 36f }
            val cur = SettingsStore.str(context, key); val n = opts.size; val bw = (cr - cl - 28f - (n - 1) * 8f) / n
            opts.forEachIndexed { i, (v, lk) ->
                val x = mx(cl + 14f + i * (bw + 8f), bw, cl, cr); val r = RectF(x, y, x + bw, y + 38f); hits.add(Hit(r, 3, key, v))
                val on = cur == v
                NeonUi.round(c, r, 12f, if (on) Color.rgb(5, 31, 43) else Color.rgb(6, 9, 16), if (on) NeonUi.cyan else Color.rgb(18, 31, 43), if (on) 1.8f else 1.2f, p)
                txt(c, s(lk), r.centerX(), r.centerY() + 5f, 12.5f, if (on) Color.WHITE else NeonUi.slate, NeonUi.bold, Paint.Align.CENTER)
            }
            y += 38f + 10f
        }
        fun dropdown(label: String, value: String, kind: Int, ref: Any?) {
            txt(c, label, lx, y + 24f, 15f, NeonUi.text, NeonUi.bold, al(true)); y += 34f
            val r = RectF(cl + 14f, y, cr - 14f, y + 42f); hits.add(Hit(r, kind, ref))
            NeonUi.round(c, r, 12f, Color.rgb(6, 9, 16), Color.rgb(18, 31, 43), 1.3f, p)
            txt(c, value, if (rtl) r.right - 14f else r.left + 14f, r.centerY() + 5f, 14f, NeonUi.text, NeonUi.bold, al(true))
            txt(c, "▾", if (rtl) r.left + 14f else r.right - 14f, r.centerY() + 5f, 14f, NeonUi.cyan, NeonUi.bold, al(false))
            y += 42f + 10f
        }
        fun slider(key: String, label: String, mn: Int, mxv: Int, step: Int) {
            val v = SettingsStore.int(context, key)
            txt(c, s(label), lx, y + 26f, 15f, NeonUi.text, NeonUi.bold, al(true))
            txt(c, "$v%", if (rtl) cl + 16f else cr - 16f, y + 26f, 13f, NeonUi.cyan, NeonUi.mono, al(false))
            val tl = cl + 24f; val tr = cr - 24f; val ty = y + 50f
            p.reset(); p.isAntiAlias = true; p.color = Color.rgb(8, 11, 18); c.drawRoundRect(RectF(tl, ty - 3f, tr, ty + 3f), 3f, 3f, p)
            val frac = (v - mn).toFloat() / (mxv - mn); val fx = if (rtl) tr - (tr - tl) * frac else tl + (tr - tl) * frac
            p.shader = LinearGradient(fx - 11f, 0f, fx + 11f, 0f, intArrayOf(Color.rgb(96, 200, 255), Color.rgb(167, 139, 250)), null, Shader.TileMode.CLAMP)
            p.setShadowLayer(8f, 0f, 0f, Color.argb(120, 100, 180, 255)); c.drawCircle(fx, ty, 11f, p)
            hits.add(Hit(RectF(tl - 12f, ty - 18f, tr + 12f, ty + 18f), 4, Sl(key, mn, mxv, step), "$tl:$tr"))
            y += 68f
        }

        when (tabs[tab]) {
            "sound" -> {
                begin(s("stgTab_sound"), "speaker")
                toggle("sound", "sound"); toggle("music", "music"); toggle("haptics", "haptics")
                slider("shakeIntensity", "shakeIntensity", 0, 100, 10); sep()
                slider("musicVolume", "musicVolume", 0, 100, 5); sep()
                slider("sfxVolume", "sfxVolume", 0, 100, 5); sep()
                slider("sfxPlayerVolume", "sfxPlayerVolume", 0, 100, 5); sep()
                slider("sfxEnemyVolume", "sfxEnemyVolume", 0, 100, 5); sep()
                slider("sfxCompanionVolume", "sfxCompanionVolume", 0, 100, 5); sep()
                slider("sfxUiVolume", "sfxUiVolume", 0, 100, 5)
                end()
            }
            "controls" -> {
                begin(s("stgTab_controls"), "gamepad")
                txt(c, s("controlType_title"), lx, y + 26f, 15f, NeonUi.text, NeonUi.bold, al(true)); y += 36f
                val cur = SettingsStore.str(context, "controlType").ifEmpty { "joystick-dynamic" }
                for ((v, lk) in listOf("joystick-static" to "controlType_static", "direct-touch" to "controlType_direct", "joystick-dynamic" to "controlType_dynamic")) {
                    val r = RectF(cl + 14f, y, cr - 14f, y + 44f); hits.add(Hit(r, 3, "controlType", v))
                    val on = cur == v
                    NeonUi.round(c, r, 12f, if (on) Color.rgb(5, 31, 43) else Color.rgb(6, 9, 16), if (on) NeonUi.cyan else Color.rgb(18, 31, 43), if (on) 2.6f else 1.2f, p)
                    txt(c, s(lk), r.centerX(), r.centerY() + 5f, 13.5f, if (on) Color.WHITE else NeonUi.slate, NeonUi.bold, Paint.Align.CENTER)
                    y += 52f
                }
                SettingsHints.t(language, when (ctl) { "direct-touch" -> "controlType_direct_hint"; "joystick-dynamic" -> "controlType_dynamic_hint"; else -> "controlType_static_hint" })
                    .takeIf { it.isNotEmpty() }?.let { hint(it); y += 4f }
                sep()
                if (ctl == "joystick-static") {
                    val side = SettingsStore.str(context, "joyPos").ifEmpty { "left" }
                    dropdown(s("joyPos_title"), s(if (side == "right") "joyPos_right" else "joyPos_left"), 7, null); sep()
                }
                if (ctl == "direct-touch") { slider("directSensitivity", "directSensitivity", 50, 500, 10); sep() }
                segRow("fireMode", "fireMode_title", listOf("auto" to "fireMode_auto", "manual" to "fireMode_manual", "hybrid" to "fireMode_hybrid"))
                hint(s("fireMode_hint")); y += 4f; sep()
                slider("buttonsOpacity", "buttonsOpacity", 20, 100, 5); sep()
                slider("buttonsSize", "buttonsSize", 60, 150, 5)
                end()
                begin(ControlsStrings.t(language, "ctl_title"), "gamepad")
                val d = devices ?: ControlsDevices(context, language).also { devices = it }
                y += 2f
                y = d.draw(c, p, cl + 14f, cr - 14f, y)
                for ((r, id) in d.chipHits) hits.add(Hit(r, 6, id))
                end()
            }
            else -> {
                begin(s("stgTab_general"), "gear")
                if (showLanguage) { dropdown(s("language"), languageNames[language] ?: language, 5, null); sep() }
                segRow("difficulty", "difficulty", listOf("normal" to "diff_normal", "hard" to "diff_hard", "nightmare" to "diff_nightmare"))
                hint(s("diffHint")); y += 4f; sep()
                toggle("synergies", "synergies", last = true); y += 4f
                val seenCombos = SettingsStore.int(context, "synCombosFound")
                hint(SynergyStrings.title(language) + " " + Integer.bitCount(seenCombos and ((1 shl SynergyStrings.COUNT) - 1)) + "/" + SynergyStrings.COUNT)
                for (i in 0 until SynergyStrings.COUNT) hint(if ((seenCombos shr i) and 1 == 1) "✓ " + SynergyStrings.name(language, i) + " — " + SynergyStrings.desc(language, i) else "🔒 ???")
                y += 4f; sep()
                toggle("dashAuto", "dash_title", last = true)
                SettingsHints.t(language, "dash_sub").takeIf { it.isNotEmpty() }?.let { hint(it) }; y += 2f; sep()
                toggle("autoPause", "autoPause_title", last = true)
                hint(s("autoPause_sub")); y += 4f
                toggle("autoPauseBlur", "autoPause_blur", true); toggle("autoPauseVisibility", "autoPause_visibility", true); toggle("autoPauseAudio", "autoPause_audio", true)
                end()
            }
        }
        c.restore()
        maxScroll = max(0f, (y + scroll) - clip.bottom)
        if (scroll > maxScroll) scroll = maxScroll

        // fixed tab row on top of the scrolling content
        NeonUi.round(c, RectF(10f, 71f, 350f, top - 2f), 0f, Color.rgb(6, 9, 16), Color.TRANSPARENT, 0f, p)
        val gap = 8f; val tw = (320f - 2 * gap) / 3f
        tabs.forEachIndexed { i, key ->
            val x = mx(20f + i * (tw + gap), tw, 10f, 350f)
            val r = RectF(x, 83f, x + tw, 121f); hits.add(Hit(r, 1, i))
            val on = i == tab
            NeonUi.round(c, r, 13f, if (on) Color.rgb(5, 31, 43) else Color.rgb(6, 9, 16), if (on) NeonUi.cyan else Color.rgb(18, 31, 43), if (on) 1.8f else 1.2f, p)
            txt(c, s("stgTab_$key"), r.centerX(), r.centerY() + 5f, 12.5f, if (on) Color.WHITE else NeonUi.slate, NeonUi.black, Paint.Align.CENTER)
        }
        c.restore()
    }

    private val languageNames = mapOf("ar" to "العربية", "en" to "English", "es" to "Español", "zh" to "简体中文", "ja" to "日本語", "fr" to "Français",
        "pt" to "Português", "ru" to "Русский", "de" to "Deutsch", "id" to "Bahasa Indonesia", "hi" to "हिन्दी", "tr" to "Türkçe")

    private fun setSlider(h: Hit, x: Float) {
        val it = h.ref as Sl; val (a, b) = h.extra.split(":").map { s -> s.toFloat() }
        var f = ((x / scale - a) / (b - a)).coerceIn(0f, 1f); if (rtl) f = 1f - f
        val raw = it.min + f * (it.max - it.min); val v = (((raw - it.min) / it.step).roundToInt() * it.step + it.min).coerceIn(it.min, it.max)
        if (v != SettingsStore.int(context, it.key)) { SettingsStore.setInt(context, it.key, v); onChanged(it.key); invalidate() }
    }

    override fun onTouchEvent(e: MotionEvent): Boolean {
        kin.onTouch(e, moved)
        val lx = e.x / scale; val ly = e.y / scale
        when (e.actionMasked) {
            MotionEvent.ACTION_DOWN -> {
                downX = e.x; downY = e.y; moved = false; startScroll = scroll
                dragSlider = hits.firstOrNull { it.kind == 4 && it.r.contains(lx, ly) }
                dragSlider?.let { setSlider(it, e.x); parent?.requestDisallowInterceptTouchEvent(true) }
            }
            MotionEvent.ACTION_MOVE -> {
                if (dragSlider != null) { setSlider(dragSlider!!, e.x); return true }
                if (abs(e.y - downY) > 8 * density) moved = true
                if (moved) { scroll = (startScroll - (e.y - downY) / scale).coerceIn(0f, maxScroll); invalidate() }
            }
            MotionEvent.ACTION_UP -> {
                if (dragSlider != null) { dragSlider = null; return true }
                if (!moved) {
                    val h = hits.firstOrNull { it.kind != 4 && it.r.contains(lx, ly) }
                    if (h != null && h.kind != 0) UiSound.click()
                    when (h?.kind) {
                        0 -> UiSound.closeThen(onClose)
                        1 -> { tab = h.ref as Int; scroll = 0f; invalidate() }
                        2 -> { val k = h.ref as String; SettingsStore.setBool(context, k, !SettingsStore.bool(context, k)); onChanged(k); invalidate() }
                        3 -> { val k = h.ref as String; SettingsStore.setStr(context, k, h.extra); onChanged(k); invalidate() }
                        5 -> onLanguage()
                        6 -> { devices?.sel = h.ref as String; invalidate() }
                        7 -> { val k = "joyPos"; SettingsStore.setStr(context, k, if (SettingsStore.str(context, k) == "right") "left" else "right"); onChanged(k); invalidate() }
                    }
                }
            }
            MotionEvent.ACTION_CANCEL -> dragSlider = null
        }
        return true
    }
}
