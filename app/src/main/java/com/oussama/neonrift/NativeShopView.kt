package com.oussama.neonrift

import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.RectF
import android.view.MotionEvent
import android.view.View
import kotlin.math.abs
import kotlin.math.max

/** Native reproduction of the original #shopPanel: header (close, title, shard pill), tab strip and the permanent-upgrade list. */
class NativeShopView(
    context: Context,
    private val language: String,
    private val onClose: () -> Unit
) : View(context) {
    private val p = Paint()
    private val rtl get() = language == "ar"
    private val skinSrc = android.graphics.Rect(); private val skinDst = RectF()
    private var scale = 1f
    private var scroll = 0f; private var maxScroll = 0f
    private val kin = KineticScroll(this, { scroll }, { scroll = it }, { maxScroll }, { scale })
    private var tabScroll = 0f; private var maxTabScroll = 0f
    private var tab = 0
    private var shardSub = 0  // _shopV8Sub: 0 = iap (buy directly), 1 = ads (watch for shards)
    private var info: String? = null
    private class Modal(val title: String, val sub: String, val color: Int, val head: String?, val lines: List<String>)
    private var modal: Modal? = null
    private var toast = ""; private var toastUntil = 0L
    private class Hit(val r: RectF, val kind: Int, val ref: Any?)
    private val hits = ArrayList<Hit>()
    private val tabs = listOf("tabUpgrades" to "⚙", "tabWeapons" to "⚔", "tabSkins" to "✦", "tabRelics" to "◆", "tabCompanions" to "♥", "tabShards" to "◇")
    private val dim = Color.rgb(100, 116, 139)
    private val orange = Color.rgb(255, 159, 67)

    private fun s(k: String) = MetaData.t(language, k)
    private fun relicName(id: String) = id + "_name"
    private fun relicDesc(id: String) = id + "_desc"
    private fun soon() = if (language == "ar") "قريباً" else "Coming soon"
    private fun al(left: Boolean) = if (left != rtl) Paint.Align.LEFT else Paint.Align.RIGHT
    private fun txt(c: Canvas, t: String, x: Float, y: Float, size: Float, col: Int, tf: android.graphics.Typeface, a: Paint.Align, sp: Float = 0f) =
        NeonUi.label(c, t, x, y, size, col, tf, a, sp, p)
    private fun mx(l: Float, w: Float) = if (rtl) 360f - l - w else l

    private fun infoBubble(c: Canvas, r: RectF, color: Int, m: Modal) {
        val bx = if (rtl) r.left + 6f else r.right - 6f - 22f
        infoBubbleAt(c, RectF(bx, r.top + 6f, bx + 22f, r.top + 28f), color, m)
    }
    private fun infoBubbleAt(c: Canvas, b: RectF, color: Int, m: Modal) {
        NeonUi.round(c, b, 11f, Color.rgb(16, 30, 46), color and 0x00FFFFFF or 0xCC000000.toInt(), 1.2f, p)
        txt(c, "!", b.centerX(), b.centerY() + 5f, 13f, color, NeonUi.bold, Paint.Align.CENTER)
        hits.add(Hit(RectF(b.left - 6f, b.top - 6f, b.right + 6f, b.bottom + 6f), 60, m))
    }
    private fun frame() { postInvalidateOnAnimation() }

    override fun onDraw(c: Canvas) {
        val w = width.toFloat(); val h = height.toFloat()
        scale = w / 360f; val lh = h / scale
        c.save(); c.scale(scale, scale)
        val t = System.nanoTime() / 1e9f
        NeonUi.backdrop(c, 360f, lh, t, p)
        hits.clear()
        val ctx = context
        // outer panel
        NeonUi.round(c, RectF(10f, 12f, 350f, lh - 12f), 22f, NeonUi.panel, Color.rgb(70, 60, 45), 1.2f, p)

        // header: close | title | shard pill
        val closeR = RectF(mx(24f, 40f), 28f, mx(24f, 40f) + 40f, 68f)
        NeonUi.round(c, closeR, 20f, Color.rgb(12, 20, 40), NeonUi.border, 1.2f, p)
        p.reset(); p.isAntiAlias = true; p.style = Paint.Style.STROKE; p.strokeWidth = 2.2f; p.strokeCap = Paint.Cap.ROUND; p.color = NeonUi.text
        c.drawLine(closeR.centerX() - 6f, closeR.centerY() - 6f, closeR.centerX() + 6f, closeR.centerY() + 6f, p)
        c.drawLine(closeR.centerX() + 6f, closeR.centerY() - 6f, closeR.centerX() - 6f, closeR.centerY() + 6f, p)
        hits.add(Hit(closeR, 0, null))
        p.reset(); p.isAntiAlias = true; p.textSize = 24f; p.typeface = NeonUi.black; p.letterSpacing = .1f; p.textAlign = Paint.Align.CENTER; p.color = NeonUi.cyan
        p.setShadowLayer(14f, 0f, 0f, NeonUi.cyan and 0x00FFFFFF or 0x88000000.toInt()); c.drawText(s("shop"), 180f, 56f, p)
        val shards = MetaStore.shards(ctx)
        val pillW = 82f
        val pill = RectF(if (rtl) 24f else 254f, 28f, (if (rtl) 24f else 254f) + pillW, 68f)
        NeonUi.round(c, pill, 14f, Color.rgb(24, 22, 28), Color.rgb(110, 90, 50), 1.2f, p)
        NeonIcons.draw(c, "shard", pill.left + 20f, pill.centerY(), 16f, NeonUi.gold, p)
        txt(c, shards.toString(), pill.left + 32f, pill.centerY() + 6.5f, 18f, NeonUi.gold, NeonUi.mono, Paint.Align.LEFT)

        // tab strip (horizontally scrollable)
        val tabW = 76f; val gap = 8f; val ty = 82f; val th = 54f
        val stripL = 24f; val stripR = 336f
        maxTabScroll = max(0f, tabs.size * (tabW + gap) - gap - (stripR - stripL))
        c.save(); c.clipRect(stripL - 4f, ty - 2f, stripR + 4f, ty + th + 2f)
        for ((i, tb) in tabs.withIndex()) {
            val x = stripL + i * (tabW + gap) - tabScroll
            val r = RectF(x, ty, x + tabW, ty + th)
            val on = i == tab
            NeonUi.round(c, r, 14f, if (on) Color.rgb(10, 36, 52) else Color.rgb(11, 18, 36), if (on) NeonUi.cyan else NeonUi.border, if (on) 1.6f else 1.1f, p, if (on) (NeonUi.cyan and 0x00FFFFFF or 0x55000000) else 0)
            txt(c, tb.second, r.centerX(), r.top + 24f, 17f, if (on) NeonUi.text else dim, NeonUi.bold, Paint.Align.CENTER)
            txt(c, s(tb.first), r.centerX(), r.top + 44f, 10.5f, if (on) NeonUi.text else dim, NeonUi.bold, Paint.Align.CENTER)
            hits.add(Hit(RectF(maxOf(r.left, stripL), r.top, minOf(r.right, stripR), r.bottom), 1, i))
        }
        c.restore()

        // content card
        val card = RectF(24f, 148f, 336f, lh - 28f)
        NeonUi.round(c, card, 20f, Color.rgb(9, 15, 32), Color.rgb(30, 50, 70), 1.2f, p)
        c.save(); c.clipRect(card.left + 6f, card.top + 6f, card.right - 6f, card.bottom - 6f)
        var y = card.top + 12f - scroll
        if (tab == 3) {
            val cl = card.left + 12f; val cr = card.right - 12f
            txt(c, RelicSlotStrings.title(language).uppercase() + " · ${RelicStore.SLOTS}", if (rtl) cr else cl, y + 12f, 11f, NeonUi.cyan, NeonUi.black, al(true))
            y += 20f
            run {  // relicsUI.js shop-slots: the 3 permanent slots (filled = icon + name, tap to remove; empty = ◇)
                val eqList = RelicData.list.filter { RelicStore.equipped(ctx, it.id) }
                val sw = (cr - cl - 16f) / 3f; val sh = 76f
                for (i in 0 until RelicStore.SLOTS) {
                    val sx = if (rtl) cr - sw - i * (sw + 8f) else cl + i * (sw + 8f)
                    val sr = RectF(sx, y, sx + sw, y + sh)
                    val rl = eqList.getOrNull(i)
                    if (sr.bottom > card.top && sr.top < card.bottom) {
                        if (rl != null) {
                            NeonUi.round(c, sr, 14f, Color.rgb(10, 20, 36), rl.color and 0x00FFFFFF or 0xAA000000.toInt(), 1.6f, p)
                            EmojiIcons.draw(c, rl.icon, sr.centerX(), sr.top + 28f, 26f, p)
                            txt(c, RelicData.t(language, relicName(rl.id)), sr.centerX(), sr.top + 58f, 10.5f, NeonUi.text, NeonUi.bold, Paint.Align.CENTER)
                            txt(c, "×", sr.right - 10f, sr.top + 15f, 15f, dim, NeonUi.black, Paint.Align.CENTER)
                            hits.add(Hit(sr, 4, rl))
                        } else {
                            NeonUi.round(c, sr, 14f, Color.rgb(8, 14, 26), Color.rgb(40, 56, 78), 1f, p)
                            txt(c, "◇", sr.centerX(), sr.top + 36f, 24f, dim, NeonUi.black, Paint.Align.CENTER)
                            txt(c, RelicSlotStrings.empty(language), sr.centerX(), sr.top + 58f, 10.5f, dim, NeonUi.bold, Paint.Align.CENTER)
                        }
                    }
                }
                y += sh + 12f
            }
            val rarCol = intArrayOf(Color.rgb(148, 163, 184), NeonUi.cyan, NeonUi.purple, NeonUi.gold)
            val gw = (cr - cl - 8f) / 2f; val gh = 178f
            for ((n, r0) in RelicData.list.withIndex()) {  // 2-column grid like the original
                val owned = RelicStore.owned(ctx, r0.id); val eq = RelicStore.equipped(ctx, r0.id)
                val col = n % 2; val row = n / 2
                val gx = if (rtl != (col == 1)) cl + gw + 8f else cl
                val r = RectF(gx, y + row * (gh + 8f), gx + gw, y + row * (gh + 8f) + gh)
                if (r.bottom > card.top && r.top < card.bottom) {
                    val rc = rarCol[r0.rarity.coerceIn(0, 3)]
                    NeonUi.round(c, r, 16f, Color.rgb(10, 20, 36), (if (eq) Color.rgb(77, 255, 184) else r0.color and 0x00FFFFFF or 0x88000000.toInt()), if (eq) 1.8f else 1.2f, p)
                    p.reset(); p.color = r0.color and 0x00FFFFFF or 0xFF000000.toInt(); c.drawRect(r.left + 14f, r.top, r.right - 14f, r.top + 2.5f, p)
                    val tile = RectF(r.centerX() - 26f, r.top + 12f, r.centerX() + 26f, r.top + 64f)
                    NeonUi.round(c, tile, 14f, Color.rgb(16, 30, 46), r0.color and 0x00FFFFFF or 0x99000000.toInt(), 1.5f, p)
                    EmojiIcons.draw(c, r0.icon, tile.centerX(), tile.centerY(), 30f, p)
                    txt(c, RelicData.t(language, relicName(r0.id)), r.centerX(), r.top + 82f, 12.5f, NeonUi.text, NeonUi.black, Paint.Align.CENTER)
                    txt(c, SkinData.t(language, "rarity_" + arrayOf("common", "rare", "epic", "legendary")[r0.rarity.coerceIn(0, 3)]) + (if (owned) "  ·  L" + RelicStore.level(ctx, r0.id) else ""), r.centerX(), r.top + 98f, 10f, rc, NeonUi.bold, Paint.Align.CENTER)
                    val bw = gw - 28f; val bx = r.left + 14f
                    val buy = RectF(bx, r.bottom - 36f, bx + bw, r.bottom - 12f)
                    val can = MetaStore.shards(ctx) >= r0.price
                    val lab: String; val fill: Int; val fg: Int
                    if (!owned) { lab = r0.price.toString(); fill = if (can) Color.rgb(255, 176, 70) else Color.rgb(60, 52, 40); fg = if (can) Color.rgb(40, 20, 0) else dim }
                    else if (eq) { lab = "✓ " + RelicData.t(language, "relic_equipped"); fill = Color.rgb(20, 60, 40); fg = Color.rgb(77, 255, 184) }
                    else { lab = RelicData.t(language, "relic_equip"); fill = Color.rgb(10, 50, 60); fg = NeonUi.cyan }
                    NeonUi.round(c, buy, 12f, fill, fg and 0x00FFFFFF or 0x99000000.toInt(), 1f, p)
                    if (!owned) NeonIcons.draw(c, "shard", buy.left + 22f, buy.centerY(), 13f, fg, p)
                    txt(c, lab, if (!owned) buy.left + 34f else buy.centerX(), buy.centerY() + 5f, 13f, fg, NeonUi.black, if (!owned) Paint.Align.LEFT else Paint.Align.CENTER)
                    hits.add(Hit(buy, 4, r0))
                    infoBubble(c, r, r0.color, Modal(RelicData.t(language, relicName(r0.id)), SkinData.t(language, "rarity_" + arrayOf("common", "rare", "epic", "legendary")[r0.rarity.coerceIn(0, 3)]), r0.color, r0.icon, listOf(RelicData.t(language, r0.id + "_desc"))))
                    if (owned) {
                        val cost = RelicStore.upgradeCost(ctx, r0)
                        val up = RectF(bx, buy.top - 30f, bx + bw, buy.top - 6f)
                        val ok = cost >= 0 && MetaStore.shards(ctx) >= cost
                        val ufg = if (ok) Color.rgb(255, 176, 70) else dim
                        NeonUi.round(c, up, 12f, Color.rgb(24, 20, 36), ufg and 0x00FFFFFF or 0x99000000.toInt(), 1f, p)
                        val lv = "L" + RelicStore.level(ctx, r0.id)
                        txt(c, if (cost < 0) "$lv ✓" else "$lv ▲ $cost", up.centerX(), up.centerY() + 5f, 12f, ufg, NeonUi.black, Paint.Align.CENTER)
                        hits.add(Hit(up, 40, r0))
                    }
                }
            }
            y += ((RelicData.list.size + 1) / 2) * (gh + 8f)
            maxScroll = max(0f, (y + scroll) - (card.bottom - 6f))
        } else if (tab == 4) {
            val cl = card.left + 12f; val cr = card.right - 12f
            val rarCol = intArrayOf(Color.rgb(148, 163, 184), NeonUi.cyan, NeonUi.purple, NeonUi.gold)
            val gw = (cr - cl - 8f) / 2f; val gh = 156f
            for ((n, k0) in CompData.list.withIndex()) {  // 2-column grid like the original
                val owned = CompStore.owned(ctx, k0.id); val eq = CompStore.active(ctx) == k0.id
                val col = n % 2; val row = n / 2
                val gx = if (rtl != (col == 1)) cl + gw + 8f else cl
                val r = RectF(gx, y + row * (gh + 8f), gx + gw, y + row * (gh + 8f) + gh)
                if (r.bottom > card.top && r.top < card.bottom) {
                    NeonUi.round(c, r, 16f, Color.rgb(10, 20, 36), (if (eq) Color.rgb(77, 255, 184) else k0.color and 0x00FFFFFF or 0x88000000.toInt()), if (eq) 1.8f else 1.2f, p)
                    p.reset(); p.color = k0.color and 0x00FFFFFF or 0xFF000000.toInt(); c.drawRect(r.left + 14f, r.top, r.right - 14f, r.top + 2.5f, p)
                    val tile = RectF(r.centerX() - 30f, r.top + 12f, r.centerX() + 30f, r.top + 72f)
                    NeonUi.round(c, tile, 14f, Color.rgb(8, 14, 26), k0.color and 0x00FFFFFF or 0x99000000.toInt(), 1.5f, p)
                    val sheetBm = ArtSheet.get(context)
                    if (sheetBm != null) {  // companion sprite (atlas comp_N = 35 + CompData index)
                        ArtSheet.src(35 + n, skinSrc)
                        skinDst.set(tile.left + 6f, tile.top + 6f, tile.right - 6f, tile.bottom - 6f)
                        p.reset(); p.isFilterBitmap = true; c.drawBitmap(sheetBm, skinSrc, skinDst, p)
                    } else EmojiIcons.draw(c, k0.icon, tile.centerX(), tile.centerY(), 30f, p)
                    txt(c, CompData.t(language, "comp_" + k0.id + "_name"), r.centerX(), r.top + 90f, 13f, NeonUi.text, NeonUi.black, Paint.Align.CENTER)
                    txt(c, SkinData.t(language, "rarity_" + arrayOf("common", "rare", "epic", "legendary")[k0.rarity.coerceIn(0, 3)]), r.centerX(), r.top + 106f, 10f, rarCol[k0.rarity.coerceIn(0, 3)], NeonUi.bold, Paint.Align.CENTER)
                    val bw = gw - 28f; val bx = r.left + 14f
                    val buy = RectF(bx, r.bottom - 36f, bx + bw, r.bottom - 12f)
                    val can = MetaStore.shards(ctx) >= k0.price
                    val lab: String; val fill: Int; val fg: Int
                    if (!owned) { lab = k0.price.toString(); fill = if (can) Color.rgb(255, 176, 70) else Color.rgb(60, 52, 40); fg = if (can) Color.rgb(40, 20, 0) else dim }
                    else if (eq) { lab = "✓ " + RelicData.t(language, "relic_equipped"); fill = Color.rgb(20, 60, 40); fg = Color.rgb(77, 255, 184) }
                    else { lab = RelicData.t(language, "relic_equip"); fill = Color.rgb(10, 50, 60); fg = NeonUi.cyan }
                    NeonUi.round(c, buy, 12f, fill, fg and 0x00FFFFFF or 0x99000000.toInt(), 1f, p)
                    if (!owned) NeonIcons.draw(c, "shard", buy.left + 22f, buy.centerY(), 13f, fg, p)
                    txt(c, lab, if (!owned) buy.left + 34f else buy.centerX(), buy.centerY() + 5f, 13f, fg, NeonUi.black, if (!owned) Paint.Align.LEFT else Paint.Align.CENTER)
                    hits.add(Hit(buy, 5, k0))
                    infoBubble(c, r, k0.color, Modal(CompData.t(language, "comp_" + k0.id + "_name"), SkinData.t(language, "rarity_" + arrayOf("common", "rare", "epic", "legendary")[k0.rarity.coerceIn(0, 3)]), k0.color, k0.icon, listOf(CompData.t(language, "comp_" + k0.id + "_desc"))))
                }
            }
            y += ((CompData.list.size + 1) / 2) * (gh + 8f)
            maxScroll = max(0f, (y + scroll) - (card.bottom - 6f))
        } else if (tab == 1) {
            val cl = card.left + 12f; val cr = card.right - 12f
            for (w0 in WeaponData.list) {
                val ch = 52f + w0.ups.size * 58f
                val r = RectF(cl, y, cr, y + ch)
                if (r.bottom > card.top && r.top < card.bottom) {
                    val acc = w0.color
                    NeonUi.round(c, r, 16f, Color.rgb(10, 20, 36), acc and 0x00FFFFFF or 0x99000000.toInt(), 1.2f, p)
                    val ix = if (rtl) r.right - 14f - 34f else r.left + 14f
                    val tile = RectF(ix, r.top + 10f, ix + 34f, r.top + 44f)
                    NeonUi.round(c, tile, 10f, Color.rgb(16, 30, 46), acc and 0x00FFFFFF or 0x66000000, 1f, p)
                    EmojiIcons.draw(c, w0.icon, tile.centerX(), tile.centerY(), 22f, p)
                    val tx = if (rtl) tile.left - 10f else tile.right + 10f
                    txt(c, WeaponData.t(language, w0.nameKey), tx, r.top + 24f, 14.5f, NeonUi.text, NeonUi.black, al(true))
                    txt(c, WeaponData.t(language, w0.tagKey), tx, r.top + 40f, 10f, acc, NeonUi.bold, al(true))
                    txt(c, "${WeaponStore.total(ctx, w0)}/${WeaponData.MAX * 3}", if (rtl) r.left + 14f else r.right - 14f, r.top + 46f, 11f, NeonUi.cyan, NeonUi.mono, al(false))
                    run { val bx = if (rtl) r.left + 10f else r.right - 10f - 22f; infoBubbleAt(c, RectF(bx, r.top + 8f, bx + 22f, r.top + 30f), acc, Modal(WeaponData.t(language, w0.nameKey), WeaponData.t(language, w0.tagKey), acc, w0.icon, listOf(WeaponData.t(language, w0.descKey)))) }
                    var uy = r.top + 52f
                    for (u in w0.ups) {
                        val lvl = WeaponStore.level(ctx, w0.id, u.key); val cost = WeaponStore.cost(lvl)
                        val row = RectF(r.left + 8f, uy, r.right - 8f, uy + 52f)
                        NeonUi.round(c, row, 12f, Color.rgb(8, 14, 28), Color.rgb(24, 38, 58), 1f, p)
                        EmojiIcons.draw(c, u.icon, if (rtl) row.right - 22f else row.left + 22f, row.top + 18f, 18f, p)
                        val ux = if (rtl) row.right - 42f else row.left + 42f
                        txt(c, WeaponData.t(language, "wup_" + u.key), ux, row.top + 22f, 12.5f, NeonUi.text, NeonUi.black, al(true))
                        val cur = if (lvl > 0) u.fmt[lvl - 1] else "—"
                        val vt = if (lvl >= WeaponData.MAX) cur else cur + (if (rtl) " → " else " → ") + u.fmt[lvl]
                        txt(c, vt, ux, row.top + 40f, 10.5f, acc, NeonUi.mono, al(true))

                        txt(c, "$lvl/${WeaponData.MAX}", if (rtl) row.left + 10f else row.right - 10f, row.top + 16f, 10f, dim, NeonUi.mono, al(false))
                        val bw = 64f; val bx = if (rtl) row.left + 10f else row.right - 10f - bw
                        val buy = RectF(bx, row.top + 24f, bx + bw, row.top + 46f)
                        if (cost < 0) {
                            NeonUi.round(c, buy, 10f, Color.rgb(20, 60, 40), Color.rgb(77, 255, 184) and 0x00FFFFFF or 0x99000000.toInt(), 1f, p)
                            txt(c, "✓ MAX", buy.centerX(), buy.centerY() + 4f, 11f, Color.rgb(77, 255, 184), NeonUi.black, Paint.Align.CENTER)
                        } else {
                            val can = MetaStore.shards(ctx) >= cost
                            NeonUi.round(c, buy, 10f, if (can) Color.rgb(255, 176, 70) else Color.rgb(60, 52, 40), Color.argb(150, 255, 200, 100), 1f, p)
                            val fg = if (can) Color.rgb(40, 20, 0) else dim
                            NeonIcons.draw(c, "shard", buy.left + 16f, buy.centerY(), 11f, fg, p)
                            txt(c, "$cost", buy.left + 28f, buy.centerY() + 4f, 12f, fg, NeonUi.black, Paint.Align.LEFT)
                            hits.add(Hit(buy, 6, w0 to u))
                        }
                        run {
                            val ibx = if (rtl) buy.right + 8f else buy.left - 8f - 22f
                            val rng = if (lvl > 0) u.fmt[lvl - 1] else "—"
                            val line = "$lvl/${WeaponData.MAX}" + (if (lvl > 0) " · $rng" else "") + (if (lvl >= WeaponData.MAX) "" else " → " + u.fmt[lvl])
                            infoBubbleAt(c, RectF(ibx, row.top + 25f, ibx + 22f, row.top + 47f), acc, Modal(WeaponData.t(language, "wup_" + u.key), WeaponData.t(language, w0.nameKey), acc, u.icon, listOf(WeaponData.t(language, "wupd_" + u.key), line)))
                        }
                        uy += 58f
                    }
                }
                y += ch + 10f
            }
            maxScroll = max(0f, (y + scroll) - (card.bottom - 6f))
        } else if (tab == 2) {
            val cl = card.left + 12f; val cr = card.right - 12f
            val rarCol = mapOf("common" to Color.rgb(148, 163, 184), "rare" to NeonUi.cyan, "epic" to NeonUi.purple, "legendary" to NeonUi.gold)
            val gw = (cr - cl - 8f) / 2f; val gh = 156f
            for ((n, sk) in SkinData.list.withIndex()) {  // 2-column grid like the original (.shop-grid)
                val own = SkinStore.owned(ctx, sk.id); val eq = SkinStore.equipped(ctx) == sk.id
                val col = n % 2; val row = n / 2
                val gx = if (rtl != (col == 1)) cl + gw + 8f else cl  // LTR: col0 left; RTL: col0 right
                val r = RectF(gx, y + row * (gh + 8f), gx + gw, y + row * (gh + 8f) + gh)
                if (r.bottom > card.top && r.top < card.bottom) {
                    NeonUi.round(c, r, 16f, Color.rgb(10, 20, 36), (if (eq) Color.rgb(77, 255, 184) else sk.color and 0x00FFFFFF or 0x88000000.toInt()), if (eq) 1.8f else 1.2f, p)
                    p.reset(); p.color = sk.color and 0x00FFFFFF or 0xFF000000.toInt(); c.drawRect(r.left + 14f, r.top, r.right - 14f, r.top + 2.5f, p)
                    val tile = RectF(r.centerX() - 30f, r.top + 12f, r.centerX() + 30f, r.top + 72f)
                    NeonUi.round(c, tile, 14f, Color.rgb(8, 14, 26), sk.color and 0x00FFFFFF or 0x99000000.toInt(), 1.5f, p)
                    val sheetBm = ArtSheet.skinCell(sk.id)?.let { ci -> ArtSheet.get(context)?.let { it to ci } }
                    if (sheetBm != null) {
                        ArtSheet.src(sheetBm.second, skinSrc)
                        skinDst.set(tile.left + 3f, tile.top + 3f, tile.right - 3f, tile.bottom - 3f)
                        p.reset(); p.isFilterBitmap = true; c.drawBitmap(sheetBm.first, skinSrc, skinDst, p)
                    } else {
                        val sx = tile.centerX(); val sy = tile.centerY()
                        p.reset(); p.isAntiAlias = true; p.color = sk.color
                        c.drawPath(android.graphics.Path().apply { moveTo(sx, sy - 16f); lineTo(sx + 13f, sy + 13f); lineTo(sx, sy + 6f); lineTo(sx - 13f, sy + 13f); close() }, p)
                    }
                    txt(c, SkinData.t(language, sk.nameKey), r.centerX(), r.top + 90f, 13f, NeonUi.text, NeonUi.black, Paint.Align.CENTER)
                    txt(c, SkinData.t(language, "rarity_" + sk.rarity), r.centerX(), r.top + 106f, 10f, rarCol[sk.rarity] ?: NeonUi.cyan, NeonUi.bold, Paint.Align.CENTER)
                    val bw = gw - 28f; val bx = r.left + 14f
                    val buy = RectF(bx, r.bottom - 36f, bx + bw, r.bottom - 12f)
                    val lab: String; val fill: Int; val fg: Int
                    if (eq) { lab = "✓ " + SkinData.t(language, "skin_equipped"); fill = Color.rgb(20, 60, 40); fg = Color.rgb(77, 255, 184) }
                    else if (own) { lab = SkinData.t(language, "skin_equip"); fill = Color.rgb(10, 50, 60); fg = NeonUi.cyan }
                    else if (sk.ad > 0) { lab = "▶ ${AdPackStore.skinWatched(context, sk.id)}/${sk.ad}"; fill = Color.rgb(40, 34, 60); fg = dim }
                    else { lab = sk.price.toString(); val can = MetaStore.shards(ctx) >= sk.price; fill = if (can) Color.rgb(255, 176, 70) else Color.rgb(60, 52, 40); fg = if (can) Color.rgb(40, 20, 0) else dim }
                    NeonUi.round(c, buy, 12f, fill, fg and 0x00FFFFFF or 0x99000000.toInt(), 1f, p)
                    val priced = !own && sk.ad == 0
                    if (priced) NeonIcons.draw(c, "shard", buy.left + 22f, buy.centerY(), 13f, fg, p)
                    txt(c, lab, if (priced) buy.left + 34f else buy.centerX(), buy.centerY() + 5f, 13f, fg, NeonUi.black, if (priced) Paint.Align.LEFT else Paint.Align.CENTER)
                    hits.add(Hit(buy, 7, sk))
                    infoBubble(c, r, sk.color, Modal(SkinData.t(language, sk.nameKey), ShopInfo.title(language), sk.color, null, ShopInfo.skin(language, sk.id)))
                }
            }
            y += ((SkinData.list.size + 1) / 2) * (gh + 8f)
            maxScroll = max(0f, (y + scroll) - (card.bottom - 6f))
        } else if (tab == 5) {
            val cl = card.left + 12f; val cr = card.right - 12f
            val icons = mapOf("shards_150" to "💎", "shards_300" to "💎💎", "shards_500" to "💎💎💎", "shards_1100" to "💎👑")
            val subW = (cr - cl - 8f) / 2f
            for (si in 0..1) {  // .shard-subtabs
                val sx = if (rtl) cr - (si + 1) * subW - si * 8f else cl + si * (subW + 8f)
                val sr = RectF(sx, y, sx + subW, y + 34f)
                val on = si == shardSub
                NeonUi.round(c, sr, 12f, if (on) Color.argb(60, 82, 247, 255) else Color.rgb(10, 20, 36), if (on) NeonUi.cyan else Color.rgb(30, 44, 70), 1.2f, p)
                txt(c, (if (si == 0) "💎 " else "📺 ") + ShopAdsStrings.t(language, if (si == 0) "shards_buy_real" else "getShards").removePrefix("◆ "), sr.centerX(), sr.centerY() + 4f, 12f, if (on) NeonUi.cyan else NeonUi.text, NeonUi.bold, Paint.Align.CENTER)
                hits.add(Hit(sr, 9, si))
            }
            y += 44f
            if (shardSub == 1) for (pk in AdPackStore.packs) {
                val r = RectF(cl, y, cr, y + 84f)
                if (r.bottom > card.top && r.top < card.bottom) {
                    val w = AdPackStore.watched(context, pk.id)
                    NeonUi.round(c, r, 16f, Color.rgb(10, 20, 36), Color.rgb(30, 44, 70), 1.4f, p)
                    val ix = if (rtl) r.right - 14f - 44f else r.left + 14f
                    val tile = RectF(ix, r.top + 14f, ix + 44f, r.top + 58f)
                    NeonUi.round(c, tile, 12f, Color.rgb(16, 30, 46), Color.argb(100, 82, 247, 255), 1f, p)
                    EmojiIcons.draw(c, "📺", tile.centerX(), tile.centerY(), 22f, p)
                    val tx = if (rtl) tile.left - 12f else tile.right + 12f
                    txt(c, ShopAdsStrings.t(language, pk.nameKey), tx, r.top + 28f, 15f, NeonUi.text, NeonUi.black, al(true))
                    txt(c, "💎 +" + pk.reward, tx, r.top + 48f, 13f, NeonUi.gold, NeonUi.mono, al(true))
                    for (i in 0 until pk.ads) {  // progress pips
                        val px = if (rtl) tx - 6f - i * 14f else tx + 6f + i * 14f
                        NeonUi.round(c, RectF(px - 5f, r.top + 62f, px + 5f, r.top + 72f), 5f, if (i < w) NeonUi.cyan else Color.argb(60, 255, 255, 255), 0, 0f, p)
                    }
                    val bw = 84f; val bx = if (rtl) r.left + 12f else r.right - 12f - bw
                    val btn = RectF(bx, r.top + 28f, bx + bw, r.top + 56f)
                    NeonUi.round(c, btn, 12f, if (w > 0) Color.rgb(40, 70, 90) else Color.rgb(82, 247, 255), Color.argb(150, 160, 240, 255), 1f, p)
                    txt(c, "📺 " + (if (w > 0) (pk.ads - w).toString() else ShopAdsStrings.t(language, "shardPackWatch").removePrefix("◆ ")), btn.centerX(), btn.centerY() + 4f, 12f, if (w > 0) NeonUi.text else Color.rgb(5, 15, 25), NeonUi.black, Paint.Align.CENTER)
                    hits.add(Hit(btn, 10, pk))
                }
                y += 94f
            } else for (pr in BillingBridge.PRODUCTS) {
                val r = RectF(cl, y, cr, y + 84f)
                if (r.bottom > card.top && r.top < card.bottom) {
                    val edge = if (pr.popular) NeonUi.cyan else if (pr.bestValue) NeonUi.gold else Color.rgb(30, 44, 70)
                    NeonUi.round(c, r, 16f, Color.rgb(10, 20, 36), edge and 0x00FFFFFF or (if (pr.popular || pr.bestValue) 0xAA000000.toInt() else 0xFF000000.toInt()), 1.4f, p, if (pr.popular || pr.bestValue) (edge and 0x00FFFFFF or 0x33000000) else 0)
                    val ix = if (rtl) r.right - 14f - 44f else r.left + 14f
                    val tile = RectF(ix, r.top + 16f, ix + 44f, r.top + 60f)
                    NeonUi.round(c, tile, 12f, Color.rgb(16, 30, 46), Color.argb(100, 255, 209, 102), 1f, p)
                    EmojiIcons.draw(c, icons[pr.id] ?: "💎", tile.centerX(), tile.centerY(), 22f, p)
                    val tx = if (rtl) tile.left - 12f else tile.right + 12f
                    txt(c, IapStrings.t(language, "iap_" + pr.id), tx, r.top + 30f, 15f, NeonUi.text, NeonUi.black, al(true))
                    txt(c, BillingBridge.price(pr.id).ifEmpty { pr.priceText }, tx, r.top + 50f, 13f, NeonUi.gold, NeonUi.mono, al(true))
                    if (pr.popular || pr.bestValue) txt(c, (if (pr.popular) "⭐ " + IapStrings.t(language, "iap_popular") else "👑 " + IapStrings.t(language, "iap_best")), tx, r.top + 70f, 10f, edge, NeonUi.bold, al(true))
                    val bw = 84f; val bx = if (rtl) r.left + 12f else r.right - 12f - bw
                    val buy = RectF(bx, r.top + 28f, bx + bw, r.top + 56f)
                    NeonUi.round(c, buy, 12f, Color.rgb(255, 176, 70), Color.argb(150, 255, 200, 100), 1f, p)
                    txt(c, "💰 " + IapStrings.t(language, "iap_buy"), buy.centerX(), buy.centerY() + 4f, 12f, Color.rgb(40, 20, 0), NeonUi.black, Paint.Align.CENTER)
                    hits.add(Hit(buy, 8, pr))
                }
                y += 94f
            }
            maxScroll = max(0f, (y + scroll) - (card.bottom - 6f))
        } else if (tab != 0) {
            txt(c, soon(), 180f, card.centerY(), 17f, dim, NeonUi.bold, Paint.Align.CENTER)
            maxScroll = 0f
        } else {
            val cl = card.left + 12f; val cr = card.right - 12f
            for (u in MetaData.upgrades) {
                val lvl = MetaStore.level(ctx, u.id); val cost = MetaStore.cost(ctx, u)
                val showInfo = info == u.id
                val ch = if (showInfo) 128f else 96f
                val r = RectF(cl, y, cr, y + ch)
                if (r.bottom > card.top && r.top < card.bottom) {
                    val accent = u.color ?: NeonUi.cyan
                    NeonUi.round(c, r, 16f, Color.rgb(10, 20, 36), accent and 0x00FFFFFF or 0x99000000.toInt(), 1.2f, p)
                    // coloured accent bar on the leading edge of the card
                    p.reset(); p.isAntiAlias = true; p.color = accent
                    c.drawRoundRect(if (rtl) RectF(r.right - 4f, r.top + 12f, r.right, r.bottom - 12f) else RectF(r.left, r.top + 12f, r.left + 4f, r.bottom - 12f), 2f, 2f, p)
                    // icon tile
                    val ix = if (rtl) r.right - 14f - 38f else r.left + 14f
                    val tile = RectF(ix, r.top + 12f, ix + 38f, r.top + 50f)
                    NeonUi.round(c, tile, 10f, Color.rgb(16, 40, 50), accent and 0x00FFFFFF or 0x66000000, 1f, p)
                    EmojiIcons.draw(c, u.icon, tile.centerX(), tile.centerY(), 24f, p)
                    val tx = if (rtl) tile.left - 10f else tile.right + 10f
                    txt(c, s("meta_${u.id}_name"), tx, r.top + 28f, 15.5f, NeonUi.text, NeonUi.black, al(true))
                    // level pill
                    val lt = "LV $lvl/${u.max}"
                    p.reset(); p.textSize = 10.5f; p.typeface = NeonUi.mono
                    val lw = p.measureText(lt) + 14f
                    val lr = if (rtl) RectF(tx - lw, r.top + 36f, tx, r.top + 54f) else RectF(tx, r.top + 36f, tx + lw, r.top + 54f)
                    NeonUi.round(c, lr, 6f, Color.rgb(10, 50, 56), Color.rgb(30, 110, 120), 1f, p)
                    txt(c, lt, lr.centerX(), lr.centerY() + 4f, 10.5f, NeonUi.cyan, NeonUi.mono, Paint.Align.CENTER)
                    // info bubble
                    val bx = if (rtl) r.left + 12f else r.right - 12f - 22f
                    val bub = RectF(bx, r.top + 10f, bx + 22f, r.top + 32f)
                    NeonUi.round(c, bub, 11f, Color.rgb(10, 40, 48), NeonUi.cyan and 0x00FFFFFF or 0x99000000.toInt(), 1.2f, p)
                    txt(c, "!", bub.centerX(), bub.centerY() + 5f, 14f, NeonUi.cyan, NeonUi.black, Paint.Align.CENTER)
                    hits.add(Hit(bub, 3, u.id))
                    // pips
                    val py = r.top + 74f
                    val pipW = 12f; val pipGap = 3f
                    val totalW = u.max * pipW + (u.max - 1) * pipGap
                    for (k in 0 until u.max) {
                        val px = if (rtl) r.right - 14f - pipW - k * (pipW + pipGap) else r.left + 14f + k * (pipW + pipGap)
                        val pr = RectF(px, py, px + pipW, py + 6f)
                        p.reset(); p.isAntiAlias = true; p.style = Paint.Style.FILL; p.color = if (k < lvl) accent else Color.rgb(30, 41, 59)
                        c.drawRoundRect(pr, 3f, 3f, p)
                    }
                    // buy button
                    val bw = 74f
                    val buy = if (rtl) RectF(r.left + 12f, r.top + 62f, r.left + 12f + bw, r.top + 88f) else RectF(r.right - 12f - bw, r.top + 62f, r.right - 12f, r.top + 88f)
                    val can = cost >= 0 && shards >= cost
                    val maxed = cost < 0
                    NeonUi.round(c, buy, 13f, if (maxed) Color.rgb(20, 60, 40) else if (can) Color.rgb(255, 176, 70) else Color.rgb(60, 52, 40), if (maxed) Color.rgb(77, 255, 184) else if (can) Color.rgb(255, 200, 100) else Color.rgb(90, 76, 50), 1f, p, if (can) 0x66FF9F43.toInt() else 0)
                    if (maxed) txt(c, "MAX", buy.centerX(), buy.centerY() + 5f, 13f, Color.rgb(77, 255, 184), NeonUi.black, Paint.Align.CENTER)
                    else {
                        NeonIcons.draw(c, "shard", buy.left + 16f, buy.centerY(), 13f, if (can) Color.rgb(40, 20, 0) else dim, p)
                        txt(c, cost.toString(), buy.left + 26f, buy.centerY() + 5.5f, 15f, if (can) Color.rgb(40, 20, 0) else dim, NeonUi.black, Paint.Align.LEFT)
                    }
                    hits.add(Hit(buy, 2, u))
                    if (showInfo) {
                        val d = s("meta_${u.id}_desc")
                        txt(c, d, if (rtl) r.right - 14f else r.left + 14f, r.top + 112f, 11.5f, NeonUi.slate, NeonUi.bold, al(true))
                    }
                }
                y += ch + 10f
            }
            maxScroll = max(0f, (y + scroll) - (card.bottom - 6f))
        }
        c.restore()
        if (System.currentTimeMillis() < toastUntil) {
            val tr = RectF(60f, lh - 80f, 300f, lh - 44f)
            NeonUi.round(c, tr, 14f, Color.rgb(20, 28, 48), NeonUi.cyan, 1.2f, p)
            txt(c, toast, 180f, tr.centerY() + 5f, 13f, NeonUi.text, NeonUi.bold, Paint.Align.CENTER)
            frame()
        }
        modal?.let { m ->
            val pw = 300f; val inner = pw - 40f
            p.reset(); p.textSize = 13f; p.typeface = NeonUi.bold
            val wrapped = m.lines.map { ShopInfo.wrap(p, it, inner) }
            val bodyH = wrapped.sumOf { it.size * 19 + 8 }.toFloat()
            val ph = 96f + bodyH + 52f
            val top = (lh - ph) / 2f
            val back = RectF(0f, 0f, 360f, lh)
            p.reset(); p.color = Color.argb(190, 2, 6, 14); c.drawRect(back, p)
            hits.add(Hit(back, 61, null))
            val pr = RectF(30f, top, 30f + pw, top + ph)
            hits.add(Hit(pr, 62, null))
            NeonUi.round(c, pr, 18f, Color.rgb(10, 16, 32), m.color and 0x00FFFFFF or 0xCC000000.toInt(), 1.6f, p)
            txt(c, m.title, 180f, pr.top + 36f, 17f, m.color, NeonUi.black, Paint.Align.CENTER)
            txt(c, m.sub, 180f, pr.top + 58f, 11f, dim, NeonUi.bold, Paint.Align.CENTER)
            m.head?.let { EmojiIcons.draw(c, it, 180f, pr.top + 80f, 26f, p) }
            var ty = pr.top + 96f + 14f
            for (ls in wrapped) { for (l in ls) { txt(c, l, 180f, ty, 13f, NeonUi.text, NeonUi.bold, Paint.Align.CENTER); ty += 19f }; ty += 8f }
            val cb = RectF(120f, pr.bottom - 42f, 240f, pr.bottom - 14f)
            NeonUi.round(c, cb, 12f, Color.rgb(10, 50, 60), NeonUi.cyan and 0x00FFFFFF or 0x99000000.toInt(), 1f, p)
            txt(c, ShopInfo.closeLabel(language), 180f, cb.centerY() + 5f, 13f, NeonUi.cyan, NeonUi.black, Paint.Align.CENTER)
            hits.add(Hit(cb, 61, null))
        }
        c.restore()
    }

    private var downX = 0f; private var downY = 0f; private var moved = false; private var startScroll = 0f; private var startTab = 0f; private var inTabs = false

    override fun onTouchEvent(e: MotionEvent): Boolean {
        kin.onTouch(e, moved && !inTabs)
        when (e.actionMasked) {
            MotionEvent.ACTION_DOWN -> { downX = e.x; downY = e.y; moved = false; startScroll = scroll; startTab = tabScroll; inTabs = (e.y / scale) in 80f..140f; return true }
            MotionEvent.ACTION_MOVE -> {
                val dx = e.x - downX; val dy = e.y - downY
                if (!moved && (abs(dx) > 12f || abs(dy) > 12f)) moved = true
                if (moved) {
                    if (inTabs) tabScroll = (startTab - dx / scale).coerceIn(0f, maxTabScroll) else scroll = (startScroll - dy / scale).coerceIn(0f, maxScroll)
                    invalidate()
                }
                return true
            }
            MotionEvent.ACTION_UP -> {
                if (moved) return true
                val lx = e.x / scale; val ly = e.y / scale
                val h = hits.lastOrNull { it.r.contains(lx, ly) } ?: return true
                if (h.kind != 0) UiSound.click()
                when (h.kind) {
                    0 -> UiSound.closeThen(onClose)
                    1 -> { tab = h.ref as Int; scroll = 0f; info = null; modal = null }
                    3 -> info = if (info == h.ref) null else h.ref as String
                    60 -> modal = h.ref as Modal
                    61 -> modal = null
                    62 -> {}
                    5 -> {
                        val kc = h.ref as CompData.Comp
                        if (!CompStore.owned(context, kc.id)) { if (CompStore.buy(context, kc)) say("✓") else say(HudStrings.notEnough(language)) }
                        else CompStore.toggle(context, kc)
                    }
                    40 -> {
                        val rl = h.ref as RelicData.Relic
                        if (RelicStore.upgradeCost(context, rl) < 0) say(RelicData.t(language, "relic_max_level"))
                        else if (RelicStore.upgrade(context, rl)) say(RelicData.t(language, "relic_upgraded") + " · " + RelicData.t(language, "relic_level") + " " + RelicStore.level(context, rl.id))
                        else say(HudStrings.notEnough(language))
                    }
                    4 -> {
                        val rl = h.ref as RelicData.Relic
                        if (!RelicStore.owned(context, rl.id)) { if (RelicStore.buy(context, rl)) say("✓") else say(HudStrings.notEnough(language)) }
                        else if (!RelicStore.toggle(context, rl)) say(HudStrings.noSlots(language))
                    }
                    8 -> {
                        val pr = h.ref as BillingBridge.Product
                        val act = context as? android.app.Activity
                        if (act == null) say(IapStrings.t(language, "iap_not_available"))
                        else { say("💰 " + IapStrings.t(language, "iap_processing")); BillingBridge.purchase(act, pr.id) { res ->
                            when (res) {
                                is BillingBridge.Result.Success -> { say("+${res.product.shards} 💎"); NativeAudio.sfx("coin"); postDelayed({ NativeAudio.sfx("achievement") }, 200) }
                                is BillingBridge.Result.Cancelled -> say(IapStrings.t(language, "iap_purchase_cancelled"))
                                is BillingBridge.Result.Error -> say(IapStrings.t(language, when (res.reason) { "not_ready" -> "iap_not_available"; "pending", "busy" -> "iap_processing"; else -> "iap_purchase_failed" }))
                            }
                            invalidate()
                        } }
                    }
                    9 -> { shardSub = h.ref as Int; scroll = 0f }
                    10 -> {
                        val pk = h.ref as AdPackStore.Pack
                        val act = context as? android.app.Activity
                        if (act == null) say(IapStrings.t(language, "iap_not_available"))
                        else AdsBridge.showRewarded(act) { ok, reason ->
                            if (ok) {
                                val got = AdPackStore.watchedOne(context, pk)
                                say(if (got > 0) "🎉 💎 +" else "✅ " + AdPackStore.watched(context, pk.id) + " / " + pk.ads)
                            } else say(ChallengeStrings.t(language, "revive_ad_failed"))  // 12 languages (was ar/en only)
                            invalidate()
                        }
                    }
                    7 -> {
                        val sk = h.ref as SkinData.Skin
                        if (SkinStore.owned(context, sk.id)) SkinStore.equip(context, sk.id)
                        else if (sk.ad > 0) {
                            val act = context as? android.app.Activity
                            if (act == null) say(IapStrings.t(language, "iap_not_available"))
                            else AdsBridge.showRewarded(act) { ok, _ ->
                                if (!ok) say("❌ " + IapStrings.t(language, "iap_not_available"))
                                else if (AdPackStore.skinAdWatched(context, sk)) say("🎨 ✓")
                                else say("✅ " + AdPackStore.skinWatched(context, sk.id) + " / " + sk.ad)
                                invalidate()
                            }
                        }
                        else if (SkinStore.buy(context, sk)) say("✓") else say(HudStrings.notEnough(language))
                    }
                    6 -> {
                        @Suppress("UNCHECKED_CAST") val pr = h.ref as Pair<WeaponData.Weapon, WeaponData.Up>
                        if (WeaponStore.buy(context, pr.first, pr.second)) say("+1 " + WeaponData.t(language, "wup_" + pr.second.key)) else say(HudStrings.notEnough(language))
                    }
                    2 -> {
                        val u = h.ref as MetaData.Upgrade
                        if (MetaStore.cost(context, u) < 0) say("MAX")
                        else if (MetaStore.buy(context, u)) say("+1 " + s("meta_${u.id}_name") + " (${MetaStore.level(context, u.id)}/${u.max})")
                        else say(HudStrings.notEnough(language))
                    }
                }
                invalidate()
                return true
            }
        }
        return true
    }

    private fun say(m: String) {
        // original: buy/upgrade -> unlock/coin, refusal -> error
        if (m == "✓" || m.startsWith("+") || m.startsWith("🎉") || m.startsWith("🎨")) UiSound.unlock()
        else if (m == HudStrings.notEnough(language) || m == HudStrings.noSlots(language) || m.contains("Not enough") || m.contains("غير كافية") || m.startsWith("❌") || m.contains("not available", true) || m.contains("slots in use") || m.contains("ممتلئة")) UiSound.error()
        toast = m; toastUntil = System.currentTimeMillis() + 1800; invalidate() }
}
