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
 * four tabs (Sound / Graphics / Controls / General), toggles, segmented choices and sliders.
 * Values live in [SettingsStore]; [onChanged] fires after every change so callers can apply them.
 */
class NativeSettingsView(
    context: Context,
    private var language: String,
    private val onChanged: (String) -> Unit,
    private val onLanguage: () -> Unit,
    private val onClose: () -> Unit,
    private val onControls: () -> Unit = {}
) : View(context) {

    private sealed class Item
    private class Toggle(val key: String, val label: String, val indent: Boolean = false) : Item()
    private class Seg(val key: String, val label: String?, val opts: List<Pair<String, String>>) : Item()
    private class Slider(val key: String, val label: String, val min: Int, val max: Int, val step: Int) : Item()
    private class Hint(val label: String) : Item()
    private class Action(val id: String, val label: String) : Item()

    private val tabs = listOf("sound", "gfx", "controls", "general")
    private var tab = 0
    private val tabItems: Map<String, List<Item>> = mapOf(
        "sound" to listOf(
            Toggle("sound", "sound"), Toggle("music", "music"),
            Seg("musicStyle", "musicStyle", listOf("calm" to "musicStyleCalm", "classic" to "musicStyleClassic", "rhythm" to "musicStyleRhythm")),
            Slider("musicVolume", "musicVolume", 0, 100, 5), Slider("sfxVolume", "sfxVolume", 0, 100, 5)),
        "gfx" to listOf(
            Slider("gfxResolution", "gfxResolution", 0, 100, 5),
            Toggle("fpsCap", "fpsCap"),  // settings.js fpsCapToggle: on = 30 fps
            Toggle("autoQuality", "autoQuality"), Hint("autoQualityHint")),
        "controls" to listOf<Item>(
            Seg("controlType", "controlType_title", listOf("joystick-static" to "controlType_static", "direct-touch" to "controlType_direct", "joystick-dynamic" to "controlType_dynamic")),
            Seg("joyPos", "joyPos_title", listOf("left" to "joyPos_left", "right" to "joyPos_right")),
            Slider("directSensitivity", "directSensitivity", 50, 500, 10),
            Slider("buttonsOpacity", "buttonsOpacity", 20, 100, 5), Slider("buttonsSize", "buttonsSize", 60, 150, 5)),
        "general" to listOf(
            Action("language", "language"), Action("controls", "ctl_title"),
            Seg("difficulty", "difficulty", listOf("normal" to "diff_normal", "hard" to "diff_hard", "nightmare" to "diff_nightmare")), Hint("diffHint"),
            Toggle("vibration", "vibration"), Toggle("dashAuto", "dash_title"),
            Toggle("autoPause", "autoPause_title"), Hint("autoPause_sub"),
            Toggle("autoPauseBlur", "autoPause_blur", true), Toggle("autoPauseVisibility", "autoPause_visibility", true), Toggle("autoPauseAudio", "autoPause_audio", true),
            Action("back", "backToMenu"))
    )
    private val fallback = mapOf("dash_title" to "Auto Dash", "closeBtn" to "Close")

    private val density = resources.displayMetrics.density
    private val p = Paint(Paint.ANTI_ALIAS_FLAG)
    private val rtl get() = language == "ar"
    private var scale = 1f; private var lh = 780f
    private var scroll = 0f; private var maxScroll = 0f
    private val kin = KineticScroll(this, { scroll }, { scroll = it }, { maxScroll }, { scale })
    private class Hit(val r: RectF, val kind: Int, val ref: Any?, val extra: String = "")
    private val hits = ArrayList<Hit>()
    private var downX = 0f; private var downY = 0f; private var moved = false
    private var dragSlider: Hit? = null; private var startScroll = 0f

    private fun s(k: String): String { val v = MenuStrings.t(language, k); return if (v == k) fallback[k] ?: k else v }
    fun setLanguage(code: String) { language = code; invalidate() }

    private fun txt(c: Canvas, t: String, x: Float, y: Float, size: Float, col: Int, tf: android.graphics.Typeface, al: Paint.Align, sp: Float = 0f) {
        p.reset(); p.isAntiAlias = true; p.color = col; p.textSize = size; p.typeface = tf; p.textAlign = al; p.letterSpacing = sp; c.drawText(t, x, y, p)
    }
    private fun mx(l: Float, w: Float, cl: Float, cr: Float) = if (rtl) cl + cr - l - w else l
    private fun al(left: Boolean) = if (left != rtl) Paint.Align.LEFT else Paint.Align.RIGHT

    override fun onDraw(c: Canvas) {
        hits.clear()
        val w = width.toFloat(); val h = height.toFloat()
        scale = w / 360f; lh = h / scale
        c.save(); c.scale(scale, scale)
        p.reset(); p.shader = LinearGradient(0f, 0f, 0f, lh, Color.rgb(4, 10, 18), Color.rgb(6, 14, 26), Shader.TileMode.CLAMP); c.drawRect(0f, 0f, 360f, lh, p)

        // header
        val close = RectF(10f, 13f, 53f, 56f); hits.add(Hit(close, 0, null))
        NeonUi.round(c, close, 21.5f, Color.rgb(8, 14, 28), NeonUi.border, 1.5f, p)
        p.reset(); p.isAntiAlias = true; p.style = Paint.Style.STROKE; p.strokeWidth = 2.2f; p.strokeCap = Paint.Cap.ROUND; p.color = NeonUi.slate
        c.drawLine(24f, 27f, 39f, 42f, p); c.drawLine(39f, 27f, 24f, 42f, p)
        txt(c, s("settings"), 180f, 40f, 19f, NeonUi.cyan, NeonUi.black, Paint.Align.CENTER, .08f)
        p.reset(); p.color = NeonUi.cyan; c.drawRoundRect(RectF(165f, 47f, 195f, 49f), 1f, 1f, p)

        // panel
        val panel = RectF(10f, 69f, 350f, lh - 14f)
        NeonUi.round(c, panel, 22f, Color.rgb(7, 12, 26), NeonUi.border, 1.5f, p)
        // tabs
        val tw = (320f - 3 * 8f) / 4f
        tabs.forEachIndexed { i, key ->
            val x = mx(20f + i * (tw + 8f), tw, 10f, 350f)
            val r = RectF(x, 89f, x + tw, 127f); hits.add(Hit(r, 1, i))
            val on = i == tab
            NeonUi.round(c, r, 13f, if (on) Color.rgb(8, 52, 72) else Color.rgb(9, 16, 32), if (on) NeonUi.cyan else Color.rgb(30, 52, 72), 1.4f, p)
            txt(c, s("stgTab_$key"), r.centerX(), r.centerY() + 5f, 12.5f, if (on) Color.WHITE else NeonUi.slate, NeonUi.black, Paint.Align.CENTER)
        }

        // content card (clipped & scrollable)
        // settings.js: the joystick side shows only for the static stick, the touch sensitivity only for direct touch
        val ctl = SettingsStore.str(context, "controlType").ifEmpty { "joystick-static" }
        val items = (tabItems[tabs[tab]] ?: emptyList()).filter { !(it is Seg && it.key == "joyPos" && ctl != "joystick-static") && !(it is Slider && it.key == "directSensitivity" && ctl != "direct-touch") }
        val top = 139f; val clip = RectF(10f, top, 350f, panel.bottom - 6f)
        c.save(); c.clipRect(clip)
        val cl = 20f; val cr = 340f; var y = top + 10f - scroll
        val cardTop = y
        // section header
        val hIcon = when (tabs[tab]) { "sound" -> "speaker"; "gfx" -> "sliders"; "controls" -> "gamepad"; else -> "gear" }
        NeonIcons.draw(c, hIcon, if (rtl) cr - 26f else cl + 26f, y + 26f, 16f, NeonUi.cyan, p)
        txt(c, s("stgTab_${tabs[tab]}").uppercase(), if (rtl) cr - 44f else cl + 44f, y + 30f, 12.5f, NeonUi.cyan, NeonUi.black, al(true), .2f)
        p.reset(); p.color = Color.rgb(24, 38, 56); c.drawRect(cl + 12f, y + 44f, cr - 12f, y + 45f, p)
        y += 52f
        for (it in items) {
            when (it) {
                is Toggle -> {
                    val on = if (it.key == "fpsCap") SettingsStore.str(context, "fpsCap") == "30" else SettingsStore.bool(context, it.key)
                    val ind = if (it.indent) 14f else 0f
                    txt(c, s(it.label), if (rtl) cr - 16f - ind else cl + 16f + ind, y + 33f, if (it.indent) 14f else 15.5f, if (it.indent) Color.rgb(203, 213, 225) else NeonUi.text, NeonUi.bold, al(true))
                    val tr = RectF(mx(cl + 252f, 52f, cl, cr), y + 12f, mx(cl + 252f, 52f, cl, cr) + 52f, y + 41f); hits.add(Hit(tr, 2, it))
                    NeonUi.round(c, tr, 14.5f, if (on) Color.rgb(24, 84, 96) else Color.rgb(24, 32, 48), if (on) Color.rgb(38, 110, 120) else Color.rgb(40, 52, 72), 1.2f, p)
                    val kx = if (on) tr.right - 15f else tr.left + 15f
                    p.reset(); p.isAntiAlias = true; p.color = if (on) NeonUi.cyan else Color.rgb(100, 116, 139)
                    if (on) p.setShadowLayer(8f, 0f, 0f, NeonUi.cyan); c.drawCircle(kx, tr.centerY(), 10.5f, p)
                    y += 54f
                }
                is Seg -> {
                    if (it.label != null) { txt(c, s(it.label), if (rtl) cr - 16f else cl + 16f, y + 24f, 15.5f, NeonUi.text, NeonUi.bold, al(true)); y += 34f }
                    val cur = SettingsStore.str(context, it.key); val n = it.opts.size; val bw = (cr - cl - 32f - (n - 1) * 8f) / n
                    it.opts.forEachIndexed { i, (v, lk) ->
                        val x = mx(cl + 16f + i * (bw + 8f), bw, cl, cr); val r = RectF(x, y, x + bw, y + 38f); hits.add(Hit(r, 3, it, v))
                        val on = cur == v
                        NeonUi.round(c, r, 13f, if (on) Color.rgb(8, 52, 72) else Color.rgb(9, 16, 32), if (on) NeonUi.cyan else Color.rgb(30, 52, 72), 1.4f, p)
                        txt(c, if (lk == "30" || lk == "60") "$lk FPS" else s(lk), r.centerX(), r.centerY() + 5f, 12.5f, if (on) Color.WHITE else NeonUi.slate, NeonUi.bold, Paint.Align.CENTER)
                    }
                    y += 38f + 14f
                }
                is Slider -> {
                    val v = SettingsStore.int(context, it.key)
                    txt(c, s(it.label), if (rtl) cr - 16f else cl + 16f, y + 26f, 15.5f, NeonUi.text, NeonUi.bold, al(true))
                    val shown = if (it.key == "gfxResolution") "%.1fx".format(java.util.Locale.US, if (v <= 50) .5f + v / 50f * .5f else 1f + (v - 50) / 50f) else "$v%"  // settings.js _gfxResLabel
                    txt(c, shown, if (rtl) cl + 16f else cr - 16f, y + 26f, 13f, NeonUi.cyan, NeonUi.mono, al(false))
                    val tl = cl + 20f; val tr = cr - 20f; val ty = y + 50f
                    p.reset(); p.isAntiAlias = true; p.color = Color.rgb(24, 32, 52); c.drawRoundRect(RectF(tl, ty - 3f, tr, ty + 3f), 3f, 3f, p)
                    val frac = (v - it.min).toFloat() / (it.max - it.min); val fx = if (rtl) tr - (tr - tl) * frac else tl + (tr - tl) * frac
                    p.shader = LinearGradient(fx - 11f, 0f, fx + 11f, 0f, intArrayOf(Color.rgb(96, 200, 255), Color.rgb(167, 139, 250)), null, Shader.TileMode.CLAMP)
                    p.setShadowLayer(8f, 0f, 0f, Color.argb(120, 100, 180, 255)); c.drawCircle(fx, ty, 11f, p)
                    hits.add(Hit(RectF(tl - 12f, ty - 18f, tr + 12f, ty + 18f), 4, it, "$tl:$tr"))
                    y += 70f
                }
                is Hint -> {
                    val txtv = s(it.label); p.reset(); p.textSize = 11.5f
                    // simple word wrap to the card width
                    val maxW = cr - cl - 32f; var line = ""; var ly = y + 14f
                    for (word in txtv.split(" ")) {
                        val t = if (line.isEmpty()) word else "$line $word"
                        if (p.measureText(t) > maxW && line.isNotEmpty()) { txt(c, line, if (rtl) cr - 16f else cl + 16f, ly, 11.5f, Color.rgb(100, 116, 139), NeonUi.bold, al(true)); ly += 16f; line = word } else line = t
                    }
                    if (line.isNotEmpty()) { txt(c, line, if (rtl) cr - 16f else cl + 16f, ly, 11.5f, Color.rgb(100, 116, 139), NeonUi.bold, al(true)); ly += 16f }
                    y = ly + 6f
                }
                is Action -> {
                    val r = RectF(cl + 16f, y + 4f, cr - 16f, y + 48f); hits.add(Hit(r, 5, it))
                    if (it.id == "back") {
                        NeonUi.round(c, r, 14f, Color.rgb(9, 16, 32), Color.rgb(30, 52, 72), 1.4f, p)
                        txt(c, s(it.label), r.centerX(), r.centerY() + 5f, 14.5f, NeonUi.text, NeonUi.black, Paint.Align.CENTER)
                    } else {
                        val isCtl = it.id == "controls"
                        txt(c, if (isCtl) ControlsStrings.t(language, "ctl_title") else s(it.label), if (rtl) cr - 16f else cl + 16f, y + 33f, 15.5f, NeonUi.text, NeonUi.bold, al(true))
                        val name = if (isCtl) "" else (languageNames[language] ?: language)
                        txt(c, "$name  ›", if (rtl) cl + 16f else cr - 16f, y + 33f, 14f, NeonUi.cyan, NeonUi.bold, al(false))
                    }
                    y += 54f
                }
            }
        }
        y += 8f
        // card border drawn after we know the height
        NeonUi.round(c, RectF(cl, cardTop, cr, y), 20f, Color.TRANSPARENT, Color.rgb(24, 38, 56), 1.5f, p)
        p.reset(); p.isAntiAlias = true; p.strokeWidth = 2f
        p.shader = LinearGradient(cl + 30f, 0f, cr - 30f, 0f, intArrayOf(Color.TRANSPARENT, NeonUi.cyan and 0x00FFFFFF or 0x88000000.toInt(), Color.TRANSPARENT), null, Shader.TileMode.CLAMP)
        c.drawLine(cl + 30f, cardTop + 1f, cr - 30f, cardTop + 1f, p)
        c.restore()
        maxScroll = max(0f, (y + scroll) - clip.bottom)
        c.restore()
    }

    private val languageNames = mapOf("ar" to "العربية", "en" to "English", "es" to "Español", "zh" to "简体中文", "ja" to "日本語", "fr" to "Français",
        "pt" to "Português", "ru" to "Русский", "de" to "Deutsch", "id" to "Bahasa Indonesia", "hi" to "हिन्दी", "tr" to "Türkçe")

    private fun setSlider(h: Hit, x: Float) {
        val it = h.ref as Slider; val (a, b) = h.extra.split(":").map { s -> s.toFloat() }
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
                        2 -> { val it = h.ref as Toggle; if (it.key == "fpsCap") SettingsStore.setStr(context, "fpsCap", if (SettingsStore.str(context, "fpsCap") == "30") "60" else "30") else SettingsStore.setBool(context, it.key, !SettingsStore.bool(context, it.key)); onChanged(it.key); invalidate() }
                        3 -> { val it = h.ref as Seg; SettingsStore.setStr(context, it.key, h.extra); onChanged(it.key); invalidate() }
                        5 -> { val it = h.ref as Action; when (it.id) { "language" -> onLanguage(); "controls" -> onControls(); else -> UiSound.closeThen(onClose) } }
                    }
                }
            }
            MotionEvent.ACTION_CANCEL -> dragSlider = null
        }
        return true
    }
}
