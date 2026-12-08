package com.oussama.neonrift

import android.content.Context
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.graphics.Canvas
import android.graphics.Paint
import android.graphics.Rect

/** The in-game 11x11 sprite atlas rebuilt as one shared bitmap for UI screens (info, shop): PNG assets + C++ art overlay. */
object ArtSheet {
    const val CELL = 96; const val CELLS = 11
    private var sheet: Bitmap? = null
    private val skinIds = listOf("default", "crimson", "frost", "emerald", "golden", "void", "inferno", "spectral")
    @JvmStatic external fun nativeArtSheet(buf: java.nio.ByteBuffer, cell: Int, cells: Int)
    /** Atlas cell of a skin (names order in NativeGameView.buildAtlas: enemy 0-13, player, boss 15-34, comp 35-46, skin 47-54). */
    fun skinCell(id: String): Int? = skinIds.indexOf(id).takeIf { it >= 0 }?.let { 47 + it }
    @Synchronized fun get(ctx: Context): Bitmap? {
        sheet?.let { if (!it.isRecycled) return it }
        return try {
            val bm = Bitmap.createBitmap(CELL * CELLS, CELL * CELLS, Bitmap.Config.ARGB_8888)
            val cv = Canvas(bm); val pt = Paint(Paint.FILTER_BITMAP_FLAG)
            for (i in 0..19) ctx.assets.open("sprites/boss_$i.png").use { st ->
                BitmapFactory.decodeStream(st)?.let { b -> val k = 15 + i; val x = (k % CELLS) * CELL; val y = (k / CELLS) * CELL; cv.drawBitmap(b, null, Rect(x, y, x + CELL, y + CELL), pt); b.recycle() }
            }
            for (i in 0..11) try { ctx.assets.open("sprites/comp_$i.png").use { st ->  // companions (cells 35..46), shop/info
                BitmapFactory.decodeStream(st)?.let { b -> val k = 35 + i; val x = (k % CELLS) * CELL; val y = (k / CELLS) * CELL; cv.drawBitmap(b, null, Rect(x, y, x + CELL, y + CELL), pt); b.recycle() }
            } } catch (e: Throwable) {}
            for (i in skinIds.indices) try { ctx.assets.open("sprites/skin_${skinIds[i]}.png").use { st ->  // designed ship sprites (cells 47..54)
                BitmapFactory.decodeStream(st)?.let { b -> val k = 47 + i; val x = (k % CELLS) * CELL; val y = (k / CELLS) * CELL; cv.drawBitmap(b, null, Rect(x, y, x + CELL, y + CELL), pt) }
            } } catch (e: Throwable) {}
            val buf = java.nio.ByteBuffer.allocateDirect(bm.byteCount)
            bm.copyPixelsToBuffer(buf); buf.rewind()
            nativeArtSheet(buf, CELL, CELLS)
            buf.rewind(); bm.copyPixelsFromBuffer(buf)
            sheet = bm; bm
        } catch (e: Throwable) { null }
    }
    fun src(cellIdx: Int, r: Rect) { r.set((cellIdx % CELLS) * CELL, (cellIdx / CELLS) * CELL, (cellIdx % CELLS) * CELL + CELL, (cellIdx / CELLS) * CELL + CELL) }
}
