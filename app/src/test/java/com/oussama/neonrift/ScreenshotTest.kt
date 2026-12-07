package com.oussama.neonrift

import android.content.Context
import android.graphics.Bitmap
import android.graphics.Canvas
import android.os.SystemClock
import android.view.MotionEvent
import android.view.View
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment
import org.robolectric.annotation.Config
import org.robolectric.annotation.GraphicsMode
import java.io.File

/** Renders every native UI screen to build/screens (PNG files) so the layout can be compared with the original game (360x780 dp, xhdpi). */
@RunWith(RobolectricTestRunner::class)
@GraphicsMode(GraphicsMode.Mode.NATIVE)
@Config(sdk = [34], qualifiers = "w360dp-h780dp-xhdpi")
class ScreenshotTest {
    private val ctx: Context get() = RuntimeEnvironment.getApplication()
    private val out = File(System.getProperty("user.dir"), "build/screens").also { it.mkdirs() }

    private fun shot(name: String, v: View, before: (View) -> Unit = {}) {
        val w = 720; val h = 1560
        v.measure(View.MeasureSpec.makeMeasureSpec(w, View.MeasureSpec.EXACTLY), View.MeasureSpec.makeMeasureSpec(h, View.MeasureSpec.EXACTLY))
        v.layout(0, 0, w, h)
        v.draw(Canvas(Bitmap.createBitmap(w, h, Bitmap.Config.ARGB_8888)))
        before(v)
        val bmp = Bitmap.createBitmap(w, h, Bitmap.Config.ARGB_8888)
        v.draw(Canvas(bmp))
        File(out, "$name.png").outputStream().use { bmp.compress(Bitmap.CompressFormat.PNG, 100, it) }
    }

    private fun tap(v: View, lx: Float, ly: Float) {
        val t = SystemClock.uptimeMillis(); val x = lx * 2f; val y = ly * 2f
        v.dispatchTouchEvent(MotionEvent.obtain(t, t, MotionEvent.ACTION_DOWN, x, y, 0))
        v.dispatchTouchEvent(MotionEvent.obtain(t, t + 40, MotionEvent.ACTION_UP, x, y, 0))
    }

    private fun scrollBy(v: View, dyLogical: Float) {
        val t = SystemClock.uptimeMillis(); val x = 360f; val y0 = 1200f
        v.dispatchTouchEvent(MotionEvent.obtain(t, t, MotionEvent.ACTION_DOWN, x, y0, 0))
        v.dispatchTouchEvent(MotionEvent.obtain(t, t + 20, MotionEvent.ACTION_MOVE, x, y0 - dyLogical * 2f, 0))
        v.dispatchTouchEvent(MotionEvent.obtain(t, t + 40, MotionEvent.ACTION_UP, x, y0 - dyLogical * 2f, 0))
    }

    @Test fun loading() { shot("01_loading_en", NativeLoadingView(ctx)); shot("01_loading_ar", NativeLoadingView(ctx).also { it.language = "ar" }) }
    @Test fun language() = shot("02_language", NativeLanguageView(ctx, "ar") {})
    @Test fun menu() { for (l in listOf("ar", "en")) shot("03_menu_$l", NativeMenuView(ctx, l, 12, 340) {}) }
    @Test fun settings() { for (l in listOf("ar", "en")) { shot("04_settings_$l", NativeSettingsView(ctx, l, {}, {}, {})) } }
    @Test fun shop() {
        for (l in listOf("ar", "en")) shot("05_shop_upgrades_$l", NativeShopView(ctx, l) {})
        shot("05_shop_upgrades_scrolled", NativeShopView(ctx, "ar") {}) { scrollBy(it, 300f) }
        shot("05_shop_relics", NativeShopView(ctx, "ar") {}) { tap(it, 300f, 110f); }
        shot("05_shop_weapons_en", NativeShopView(ctx, "en") {}) { tap(it, 130f, 110f) }
        shot("05_shop_skins_en", NativeShopView(ctx, "en") {}) { tap(it, 200f, 110f) }
    }
    @Test fun story() { shot("06_story", NativeStoryView(ctx, "ar", {}, {})); shot("06_story_en", NativeStoryView(ctx, "en", {}, {})); shot("06_story_levels", NativeStoryView(ctx, "en", {}, {})) { tap(it, 180f, 200f) } }
    @Test fun achievements() { shot("07_achievements_ar", NativeAchievementsView(ctx, "ar") {}); shot("07_achievements_en", NativeAchievementsView(ctx, "en") {}) }
    @Test fun daily() = shot("08_daily", NativeDailyView(ctx, "ar") {})
    @Test fun challenge() = shot("09_challenge", NativeChallengeView(ctx, "ar", {}, {}))
    @Test fun info() { shot("10_info_enemies", NativeInfoView(ctx, "ar") {}); shot("10_info_bosses", NativeInfoView(ctx, "ar") {}) { tap(it, 260f, 108f) } }
    @Test fun hud() = shot("11_hud", InGameHudView(ctx, "ar").also { it.update(floatArrayOf(7f, 40f, 100f, 12f, 63f, 100f, 0f, 0f, 143f, 0f, 0f, 0f)) })
    @Test fun gameover() = shot("12_gameover", GameOverView(ctx, "ar", 143, 12, 7, 9, 250, {}, {}))
    @Test fun gameoverEn() = shot("12_gameover_en", GameOverView(ctx, "en", 143, 12, 7, 9, 250, {}, {}))
    @Test fun stats() = shot("13_stats", NativeStatsView(ctx, "ar", mapOf("statLvl" to "7", "statHp" to "80 / 100"), {}))
    @Test fun storyResult() = shot("14_story_result", StoryResultView(ctx, "ar", 7, true, 2, 6, true, {}, {}, {}))
    @Test fun storyResultFail() = shot("14_story_result_fail", StoryResultView(ctx, "en", 7, false, 0, 6, true, {}, {}, {}))
    @Test fun controls() = shot("15_controls", NativeSettingsView(ctx, "ar", {}, {}, {}).also { it.setTab(1) })
}
