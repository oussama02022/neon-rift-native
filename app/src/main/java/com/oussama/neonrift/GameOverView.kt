package com.oussama.neonrift

import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.RectF
import android.view.MotionEvent
import android.view.View

/** Game-over screen matching the original #gameover panel: red title, stat tiles, total shards, Try Again / Menu. */
class GameOverView(
    context: Context, private val language: String,
    private val kills: Int, private val waves: Int, private val level: Int,
    private var runShards: Int, private var totalShards: Int,
    private val onRetry: () -> Unit, private val onMenu: () -> Unit,
    private val won: Boolean = false,  // endless: all 200 waves cleared (state._endlessVictory)
    private val summary: List<Triple<String, String, String>> = emptyList(),  // runSummary chips: icon, label, value
    private val record: String? = null,  // 'New best wave!' line
    private val onDouble: ((done: (Boolean) -> Unit) -> Unit)? = null,  // doubleRewardBtn: rewarded ad, then the run shards are added once more
    private val reviveLeft: Int = 0,  // watchAdBtn: «Watch Ad (n)» revive from the game-over screen (3 per run); 0 = hidden
    private val onRevive: ((done: (Boolean) -> Unit) -> Unit)? = null
) : View(context) {
    private val d = resources.displayMetrics.density
    private val p = Paint(Paint.ANTI_ALIAS_FLAG)
    private val ar = language == "ar"
    private var scale = 1f; private var offY = 0f
    private val retryR = RectF(); private val menuR = RectF(); private val dblR = RectF(); private val revR = RectF(); private var revBusy = false
    private var doubled = false; private var dblBusy = false
    private fun dblShown() = onDouble != null && runShards > 0 && !doubled
    private fun revShown() = onRevive != null && reviveLeft > 0 && !won
    private fun extras() = (if (dblShown()) 1 else 0) + (if (revShown()) 1 else 0)
    private var down = 0
    private fun t(en: String, a: String) = if (ar) a else en
    init { isClickable = true }

    override fun onDraw(c: Canvas) {
        val h = height / d; val w = width / d
        scale = minOf(1f, h / (700f + 70f * extras()))
        c.save(); c.scale(d, d)
        p.reset(); p.color = Color.argb(235, 4, 6, 14); c.drawRect(0f, 0f, w, h, p)
        c.save(); c.scale(scale, scale)
        val ww = w / scale; val hh = h / scale
        val top = (hh - (640f + 68f * extras())) / 2f
        val title = if (won) "\uD83C\uDFC6 " + (WIN_TITLES[language] ?: WIN_TITLES.getValue("en")) else MenuStrings.t(language, "gameover")
        NeonUi.label(c, title, ww / 2f, top + 36f, if (won) 22f else 26f, if (won) Color.rgb(255, 209, 102) else Color.rgb(255, 77, 109), NeonUi.black, Paint.Align.CENTER, if (ar) 0f else .12f, p)
        val tiles = listOf(
            Triple("bolt", Color.rgb(82, 247, 255), HudStrings.kills(language) to "$kills"),
            Triple("chart", Color.rgb(77, 255, 184), HudStrings.waves(language) to "$waves"),
            Triple("star", Color.rgb(255, 209, 102), HudStrings.lvl(language) to "$level"),
            Triple("shard", Color.rgb(255, 209, 102), HudStrings.run(language) to "+$runShards"))
        val tw = (ww - 40f - 10f) / 2f
        for ((i, tl) in tiles.withIndex()) {
            val x = 20f + (i % 2) * (tw + 10f); val y = top + 60f + (i / 2) * 106f
            val r = RectF(x, y, x + tw, y + 96f)
            val gold = i == 3
            NeonUi.round(c, r, 14f, Color.rgb(8, 14, 28), if (gold) Color.argb(120, 255, 209, 102) else Color.rgb(28, 40, 62), 1f, p)
            NeonIcons.draw(c, tl.first, r.centerX(), y + 24f, 22f, tl.second, p)
            NeonUi.label(c, tl.third.second, r.centerX(), y + 62f, 20f, if (gold) Color.rgb(255, 209, 102) else Color.rgb(232, 244, 255), NeonUi.mono, Paint.Align.CENTER, 0f, p)
            NeonUi.label(c, tl.third.first, r.centerX(), y + 82f, 10f, Color.rgb(122, 136, 165), NeonUi.black, Paint.Align.CENTER, .08f, p)
        }
        val tr = RectF(20f, top + 284f, ww - 20f, top + 340f)
        NeonUi.round(c, tr, 14f, Color.rgb(8, 14, 28), Color.argb(120, 255, 209, 102), 1f, p)
        NeonIcons.draw(c, "trophy", tr.left + 56f, tr.centerY(), 20f, Color.rgb(255, 209, 102), p)
        NeonUi.label(c, HudStrings.totalShards(language), tr.left + 80f, tr.centerY() + 4f, 11f, Color.rgb(255, 209, 102), NeonUi.black, Paint.Align.LEFT, .06f, p)
        NeonUi.label(c, "$totalShards", tr.right - 40f, tr.centerY() + 7f, 20f, Color.rgb(232, 244, 255), NeonUi.mono, Paint.Align.RIGHT, 0f, p)
        var sy = top + 350f  // goSummary chips
        for (ch in summary) {
            val r = RectF(20f, sy, ww - 20f, sy + 24f)
            NeonUi.round(c, r, 10f, Color.rgb(8, 14, 28), Color.rgb(28, 40, 62), 1f, p)
            EmojiIcons.draw(c, ch.first, if (ar) r.right - 20f else r.left + 20f, r.centerY(), 13f, p)
            NeonUi.label(c, ch.second, if (ar) r.right - 38f else r.left + 38f, r.centerY() + 4f, 10f, Color.rgb(122, 136, 165), NeonUi.black, if (ar) Paint.Align.RIGHT else Paint.Align.LEFT, 0f, p)
            NeonUi.label(c, ch.third, if (ar) r.left + 12f else r.right - 12f, r.centerY() + 4f, 12f, Color.rgb(232, 244, 255), NeonUi.mono, if (ar) Paint.Align.LEFT else Paint.Align.RIGHT, 0f, p)
            sy += 28f
        }
        if (record != null) { NeonUi.label(c, "🏆 ", ww / 2f, sy + 14f, 13f, Color.rgb(255, 209, 102), NeonUi.black, Paint.Align.CENTER, 0f, p); sy += 26f }
        val shift = if (summary.isEmpty() && record == null) 0f else sy - (top + 350f) + 6f
        var dy = 0f
        if (revShown()) {  // 📺 Watch Ad (n): revive and keep playing
            revR.set(20f, top + 372f + shift, ww - 20f, top + 426f + shift)
            p.reset(); p.isAntiAlias = true
            NeonUi.round(c, revR, 14f, Color.argb(40, 82, 247, 255), Color.argb(200, 82, 247, 255), 1.5f, p)
            val lab = if (revBusy) "\u23F3 " + AdHelperStrings.t(language, "adLoading") else "\uD83D\uDCFA " + AdHelperStrings.t(language, "watchAd").removePrefix("◆ ") + " (" + reviveLeft + ")"
            NeonUi.label(c, lab, revR.centerX(), revR.centerY() + 6f, 15f, Color.rgb(82, 247, 255), NeonUi.black, Paint.Align.CENTER, 0f, p)
            dy += 68f
        } else revR.setEmpty()
        if (dblShown()) {  // 🎬 «Double Shards ×2 (+run)» button above Try Again (gameover.js doubleRewardBtn)
            dblR.set(20f, top + 372f + shift + dy, ww - 20f, top + 426f + shift + dy)
            p.reset(); p.isAntiAlias = true
            NeonUi.round(c, dblR, 14f, Color.argb(40, 255, 209, 102), Color.argb(200, 255, 209, 102), 1.5f, p)
            val lab = if (dblBusy) "\u23F3 " + AdHelperStrings.t(language, "adLoading") else "\uD83C\uDFAC " + AdHelperStrings.t(language, "doubleReward") + " (+" + runShards + ")"
            NeonUi.label(c, lab, dblR.centerX(), dblR.centerY() + 6f, 15f, Color.rgb(255, 209, 102), NeonUi.black, Paint.Align.CENTER, 0f, p)
            dy += 68f
        } else dblR.setEmpty()
        retryR.set(20f, top + 372f + shift + dy, ww - 20f, top + 426f + shift + dy)
        menuR.set(20f, top + 440f + shift + dy, ww - 20f, top + 494f + shift + dy)
        p.reset(); p.isAntiAlias = true
        p.shader = android.graphics.LinearGradient(retryR.left, 0f, retryR.right, 0f, Color.rgb(82, 247, 255), Color.rgb(236, 72, 153), android.graphics.Shader.TileMode.CLAMP)
        c.drawRoundRect(retryR, 14f, 14f, p); p.shader = null
        NeonIcons.draw(c, "refresh", ww / 2f - 50f, retryR.centerY(), 20f, Color.rgb(8, 12, 24), p)
        NeonUi.label(c, StatsStrings.t(language, "story_tryAgain"), ww / 2f + 4f, retryR.centerY() + 6f, 16f, Color.rgb(8, 12, 24), NeonUi.black, Paint.Align.CENTER, 0f, p)
        NeonUi.round(c, menuR, 14f, Color.rgb(8, 14, 28), Color.rgb(28, 40, 62), 1f, p)
        NeonUi.label(c, MenuStrings.t(language, "backToMenu"), menuR.centerX(), menuR.centerY() + 6f, 16f, Color.rgb(150, 165, 190), NeonUi.black, Paint.Align.CENTER, 0f, p)
        c.restore(); c.restore()
    }

    override fun onTouchEvent(e: MotionEvent): Boolean {
        val x = e.x / d / scale; val y = e.y / d / scale
        val hit = if (retryR.contains(x, y)) 1 else if (menuR.contains(x, y)) 2 else if (dblShown() && dblR.contains(x, y)) 3 else if (revShown() && revR.contains(x, y)) 4 else 0
        if (e.actionMasked == MotionEvent.ACTION_DOWN) down = hit
        if (e.actionMasked == MotionEvent.ACTION_UP) { if (down != 0 && down == hit) {
            UiSound.click()
            when (hit) {
                1 -> onRetry(); 2 -> onMenu()
                4 -> if (!revBusy) { revBusy = true; invalidate(); onRevive?.invoke { ok -> revBusy = false; invalidate() } }
                3 -> if (!dblBusy && !doubled) { dblBusy = true; invalidate(); onDouble?.invoke { ok -> dblBusy = false; if (ok) { doubled = true; totalShards += runShards; runShards *= 2 }; invalidate() } }
            }
        }; down = 0 }
        return true
    }
}

/** gameover.js _ENDLESS_WIN_TITLE */
private val WIN_TITLES = mapOf(
    "ar" to "أكملت الـ 200 موجة!", "en" to "ALL 200 WAVES CLEARED!", "hi" to "सभी 200 वेव पूरी!", "tr" to "200 DALGANIN TAMAMI TEMİZLENDİ!",
    "fr" to "200 VAGUES TERMINÉES !", "zh" to "已通关全部 200 波！", "es" to "¡200 OLEADAS COMPLETADAS!", "ja" to "全200ウェーブ制覇！",
    "pt" to "200 ONDAS CONCLUÍDAS!", "ru" to "ВСЕ 200 ВОЛН ПРОЙДЕНЫ!", "de" to "ALLE 200 WELLEN GESCHAFFT!", "id" to "SEMUA 200 GELOMBANG SELESAI!")
