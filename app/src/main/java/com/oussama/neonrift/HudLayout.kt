package com.oussama.neonrift

import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.RectF
import android.view.MotionEvent
import android.view.View

/** hudCustomizer.js: per-item position (centre as a fraction of the screen), size 50-200 % and opacity 15-100 %. Prefs "neon_hudlayout". */
object HudLayout {
    class Item(val id: String, val ar: String, val en: String, val wDp: Int, val hDp: Int, val bottomDp: Int, val rightDp: Int, val leftDp: Int = -1, val topDp: Int = -1, val centerX: Boolean = false)
    /** Default places match the layout params in MainActivity.startGame (bottom-right anchored). */
    val items = listOf(
        Item("dashBtn", "زر الداش", "Dash button", 78, 78, 40, 28),
        Item("weaponSwitchBtn", "زر تبديل السلاح", "Weapon switch", 60, 60, 48, 118),
        Item("nukeBtn", "زر القنبلة", "Nuke button", 70, 70, 130, 32),
        Item("joystick", "عصا التحكم", "Joystick", 140, 140, 24, 0, leftDp = 18),
        // InGameHudView cards (drawn on a canvas; default rects = the ones in InGameHudView.onDraw)
        Item("hudHp", "بطاقة الصحة", "Health card", 108, 24, 0, 0, leftDp = 8, topDp = 8),
        Item("hudWave", "بطاقة الموجة", "Wave card", 140, 22, 0, 0, topDp = 8, centerX = true),
        Item("hudLevel", "بطاقة المستوى", "Level card", 108, 24, 0, 8, topDp = 8),
        Item("hudEnemies", "عدّاد الأعداء", "Enemy counter", 56, 18, 0, 10, topDp = 62),
        Item("hudComp", "شارة المرافق", "Companion badge", 108, 24, 226, 0, leftDp = 10))
    /** InGameHudView draw-slot (fade index) -> HudLayout item id. */
    val cardSlots = mapOf(0 to "hudHp", 1 to "hudWave", 2 to "hudLevel", 3 to "hudEnemies", 6 to "hudComp")
    class Cfg(var cx: Float = Float.NaN, var cy: Float = Float.NaN, var s: Int = 100, var o: Int = 100)
    private fun p(c: Context) = c.getSharedPreferences("neon_hudlayout", Context.MODE_PRIVATE)
    fun load(c: Context, id: String): Cfg {
        val sp = p(c)
        return Cfg(sp.getFloat("${id}_cx", Float.NaN), sp.getFloat("${id}_cy", Float.NaN), sp.getInt("${id}_s", 100).coerceIn(50, 200), sp.getInt("${id}_o", 100).coerceIn(15, 100))
    }
    fun save(c: Context, id: String, cfg: Cfg) {
        val e = p(c).edit().putInt("${id}_s", cfg.s).putInt("${id}_o", cfg.o)
        if (cfg.cx.isNaN() || cfg.cy.isNaN()) e.remove("${id}_cx").remove("${id}_cy") else e.putFloat("${id}_cx", cfg.cx).putFloat("${id}_cy", cfg.cy)
        e.apply()
    }
    fun reset(c: Context, id: String) { p(c).edit().remove("${id}_cx").remove("${id}_cy").remove("${id}_s").remove("${id}_o").apply() }
    fun resetAll(c: Context) { p(c).edit().clear().apply() }

    /** Default centre in dp for a screen of w x h dp. */
    fun defaultCentre(it: Item, w: Float, h: Float): Pair<Float, Float> {
        val x = if (it.centerX) w / 2f else if (it.leftDp >= 0) it.leftDp + it.wDp / 2f else w - it.rightDp - it.wDp / 2f
        val y = if (it.topDp >= 0) it.topDp + it.hDp / 2f else h - it.bottomDp - it.hDp / 2f
        return x to y
    }

    /** Applies the saved layout to an already laid-out button of the game screen. */
    fun apply(c: Context, v: View, id: String, wPx: Int, hPx: Int) {
        val it = items.firstOrNull { x -> x.id == id } ?: return
        val cfg = load(c, id); val d = c.resources.displayMetrics.density
        val (dx, dy) = defaultCentre(it, wPx / d, hPx / d)
        v.scaleX = cfg.s / 100f; v.scaleY = cfg.s / 100f; v.alpha = cfg.o / 100f
        if (!cfg.cx.isNaN()) { v.translationX = (cfg.cx * wPx / d - dx) * d; v.translationY = (cfg.cy * hPx / d - dy) * d }
    }
}

/** hudCustomizer.js edit mode: drag a button, tap to select, then change its size / opacity. Pure canvas. */
class HudEditView(context: Context, private val language: String, private val onDone: () -> Unit) : View(context) {
    private val d = resources.displayMetrics.density
    private val p = Paint(Paint.ANTI_ALIAS_FLAG)
    private val cfg = HudLayout.items.associate { it.id to HudLayout.load(context, it.id) }.toMutableMap()
    private var sel = 0
    private var drag = -1
    private var gx = 0f; private var gy = 0f
    private val hits = ArrayList<Pair<RectF, String>>()
    private fun t(ar: String, en: String) = if (language == "ar") ar else en

    private fun centre(i: Int, w: Float, h: Float): Pair<Float, Float> {
        val it = HudLayout.items[i]; val c = cfg.getValue(it.id)
        return if (c.cx.isNaN()) HudLayout.defaultCentre(it, w, h) else (c.cx * w) to (c.cy * h)
    }

    override fun onDraw(c: Canvas) {
        val w = width / d; val h = height / d
        c.save(); c.scale(d, d)
        p.reset(); p.color = Color.argb(245, 4, 6, 14); c.drawRect(0f, 0f, w, h, p)
        NeonUi.label(c, t("اسحب أي عنصر لتحريكه • المس عنصراً لتعديل حجمه وشفافيته", "Drag any item to move it • tap one to adjust its size and opacity"), w / 2f, 40f, 11f, Color.rgb(160, 175, 200), NeonUi.black, Paint.Align.CENTER, 0f, p)
        hits.clear()
        for ((i, it) in HudLayout.items.withIndex()) {
            val cf = cfg.getValue(it.id); val (cx, cy) = centre(i, w, h)
            val hw = it.wDp * cf.s / 200f; val hh = it.hDp * cf.s / 200f
            val r = RectF(cx - hw, cy - hh, cx + hw, cy + hh)
            NeonUi.round(c, r, 14f, Color.argb((cf.o * 2.2f).toInt().coerceIn(30, 220), 10, 18, 36), if (i == sel) NeonUi.cyan else Color.rgb(60, 80, 110), if (i == sel) 2.5f else 1f, p)
            NeonUi.label(c, t(it.ar, it.en), cx, cy + 3f, 8f, Color.WHITE, NeonUi.black, Paint.Align.CENTER, 0f, p)
            hits.add(r to "item$i")
        }
        val it = HudLayout.items[sel]; val cf = cfg.getValue(it.id)
        val py = h - 150f
        NeonUi.round(c, RectF(12f, py, w - 12f, h - 12f), 14f, Color.argb(235, 8, 14, 28), Color.rgb(28, 40, 62), 1f, p)
        NeonUi.label(c, t(it.ar, it.en), w / 2f, py + 20f, 13f, NeonUi.cyan, NeonUi.black, Paint.Align.CENTER, 0f, p)
        fun row(y: Float, name: String, v: String, minus: String, plus: String) {
            NeonUi.label(c, name, 24f, y + 6f, 11f, Color.rgb(200, 215, 235), NeonUi.black, Paint.Align.LEFT, 0f, p)
            NeonUi.label(c, v, w / 2f, y + 6f, 12f, NeonUi.gold, NeonUi.mono, Paint.Align.CENTER, 0f, p)
            val m = RectF(w - 112f, y - 12f, w - 70f, y + 14f); val pl = RectF(w - 62f, y - 12f, w - 20f, y + 14f)
            for ((rr, ch, id) in listOf(Triple(m, "−", minus), Triple(pl, "+", plus))) {
                NeonUi.round(c, rr, 8f, Color.rgb(14, 24, 44), Color.rgb(35, 55, 78), 1f, p)
                NeonUi.label(c, ch, rr.centerX(), rr.centerY() + 6f, 16f, Color.WHITE, NeonUi.black, Paint.Align.CENTER, 0f, p); hits.add(rr to id)
            }
        }
        row(py + 48f, t("الحجم", "Size"), "${cf.s}%", "s-", "s+")
        row(py + 82f, t("الشفافية", "Opacity"), "${cf.o}%", "o-", "o+")
        val bw = (w - 24f - 16f) / 3f
        val btns = listOf(t("إعادة العنصر", "Reset item") to "r1", t("إعادة الكل", "Reset all") to "rall", t("تم", "Done") to "done")
        for ((k, b) in btns.withIndex()) {
            val rr = RectF(12f + k * (bw + 8f), h - 56f, 12f + k * (bw + 8f) + bw, h - 20f)
            NeonUi.round(c, rr, 10f, if (b.second == "done") NeonUi.cyan else Color.rgb(14, 24, 44), Color.rgb(35, 55, 78), 1f, p)
            NeonUi.label(c, b.first, rr.centerX(), rr.centerY() + 5f, 12f, if (b.second == "done") Color.rgb(8, 12, 24) else Color.WHITE, NeonUi.black, Paint.Align.CENTER, 0f, p)
            hits.add(rr to b.second)
        }
        c.restore()
    }

    override fun onTouchEvent(e: MotionEvent): Boolean {
        val w = width / d; val h = height / d; val x = e.x / d; val y = e.y / d
        when (e.actionMasked) {
            MotionEvent.ACTION_DOWN -> {
                drag = -1
                for ((r, id) in hits.reversed()) if (r.contains(x, y) && id.startsWith("item")) { drag = id.substring(4).toInt(); sel = drag; val (cx, cy) = centre(drag, w, h); gx = x - cx; gy = y - cy; break }
                invalidate()
            }
            MotionEvent.ACTION_MOVE -> if (drag >= 0) {
                val cf = cfg.getValue(HudLayout.items[drag].id)
                cf.cx = ((x - gx) / w).coerceIn(-0.5f, 1.5f); cf.cy = ((y - gy) / h).coerceIn(-0.5f, 1.5f); invalidate()
            }
            MotionEvent.ACTION_UP -> {
                if (drag < 0) for ((r, id) in hits) if (r.contains(x, y) && !id.startsWith("item")) {
                    val it = HudLayout.items[sel]; val cf = cfg.getValue(it.id)
                    when (id) {
                        "s-" -> cf.s = (cf.s - 5).coerceAtLeast(50); "s+" -> cf.s = (cf.s + 5).coerceAtMost(200)
                        "o-" -> cf.o = (cf.o - 5).coerceAtLeast(15); "o+" -> cf.o = (cf.o + 5).coerceAtMost(100)
                        "r1" -> cfg[it.id] = HudLayout.Cfg()
                        "rall" -> for (k in cfg.keys.toList()) cfg[k] = HudLayout.Cfg()
                        "done" -> { for ((k, v) in cfg) HudLayout.save(context, k, v); onDone() }
                    }
                    break
                }
                drag = -1; invalidate()
            }
        }
        return true
    }
}
