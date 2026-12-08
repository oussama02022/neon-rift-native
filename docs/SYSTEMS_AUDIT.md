# تدقيق شامل لأنظمة الأصل (JS) مقابل النسخة Native — بند المالك 69

تاريخ التدقيق: 2026-12-08. المصدر المقارَن: `neon-rift.zip` (110 ملف JS خارج `pixi.min.js`) مقابل `app/src/main` و`tests/`.

## طريقة التدقيق وحدودها
1. **جرد على مستوى الملف:** لكل ملف JS في الأصل بُحث عن ملفات C++/Kotlin التي تذكره بالاسم (تعليقات «منقول من js/…»)، ثم فُحصت يدوياً الملفات التي لا يظهر لها ذكر (قد تكون منقولة تحت اسم آخر).
2. **الحالة:** ✅ منقول ومغطّى باختبار مضيف أو بمقارنة بيانات آلية (`tools/check_data.sh`) · 🔶 منقول جزئياً أو بقرار تصميم مختلف أو ينتظر تأكيد جهاز · ❌ لا نظير له في Native.
3. **الحدود:** لم تُقارَن الأسطر واحداً واحداً. الحالات ✅ تعتمد على اختبارات المستودع وعلى ما سُجّل في `OWNER_REVIEW_PLAN.md` و`CONVERSION_PLAN.md`. Kotlin لا يُترجَم محلياً (يؤكده CI)، وكل ما يخص الشكل على الشاشة يحتاج تأكيد جهاز.

## ملخص
- **❌ أنظمة غير منقولة (3):** تخصيص واجهة اللعب (HUD)، أزرار Play Games في القائمة، مساعد الإعلانات.
- **🔶 منقول جزئياً أو مختلف (5):** `worldFX` (طبقات العالم)، `enemyHD`، اللغات (12 لغة في كل النصوص)، الجودة (حُذفت بقرار المالك)، أنظمة الإعلانات والشراء (تنتظر جهازاً).
- **باقي الأنظمة ✅** في النواة (اللعب) وأغلب الواجهات.

## 1) النواة والمحاكاة (`core/`, `entities/`, `main.js`, `modes/`)

| ملف الأصل | النظير Native | الحالة | ملاحظات / المتبقي |
|---|---|---|---|
| `core/config.js`, `state.js`, `utils.js` | `Data.h`, `GameState.h`, `Game.h` | ✅ | مقارنة آلية: `tools/check_data.sh` (أعداء، أسلحة، ثوابت، ترقيات). |
| `core/storyConfig.js` | `Data.h`, `StoryBoss.h`, `InfoStoryData.kt` | ✅ | 942 قيمة، 0 اختلاف. |
| `core/fixedStep.js`, `main.js` (حلقة اللعب) | `FixedStep.h`, `native-lib.cpp`, `Game.cpp` | ✅ | |
| `core/input.js`, `controls.js` | `Game.h` (إدخال)، `NativeGameView.kt`, `controls_test` | ✅ | أنماط التحكم F8 مغطّاة. |
| `core/challenges.js` | `Challenges.h` | ✅ | 900 تحدٍّ مطابق (`challenges_test`). |
| `core/perf.js`, `quality.js`, `autoQuality.js` | — (حُذفت) | ✅ بقرار المالك | بند 11/40: لا خيارات رسم؛ ميزانية ثابتة (448 جسيماً، 75% نجوم) في `native-lib.cpp`. |
| `core/orientation.js`, `device.js`, `engine.js`, `preloadTextures.js`, `sdk.js` | `AndroidManifest`/`MainActivity.kt`/`NeonRiftApp.kt` | ✅ (غير لازمة) | خاصة بالمتصفح/Pixi. |
| `core/security.js` | `SecurityGuard.kt` | 🔶 | بصمة الشهادة `EXPECTED_CERT_SHA256` إجراء للمالك. |
| `entities/player.js` | `Player.cpp` | ✅ | اتجاه/اندفاع/تصويب (بنود 6، 7، 17، 32). |
| `entities/enemy.js`, `enemyAI.js`, `enemyExtra.js` | `Enemies.cpp`, `EnemyAI.cpp` | ✅ | `enemies_test`, `enemyai_test`. |
| `entities/boss.js`, `storyBoss.js`, `storyEnemy.js`, `tankCannon.js` | `Bosses.cpp`, `StoryBosses.cpp`, `StoryEnemies.cpp` | ✅ | `bosses_test`, `storyboss_test`. |
| `entities/bullet.js`, `orb.js` | `Bullets.cpp`, `Orbs.cpp`, `Areas.cpp` | ✅ | |
| `modes/endless.js`, `story.js` | `Game.cpp`, `StoryBosses.cpp`, `storycarry_test` | ✅ | تأكيد تسلسل المراحل/النجوم على جهاز (بنود 23، 39). |

## 2) الأنظمة (`systems/`)

| ملف الأصل | النظير Native | الحالة | ملاحظات / المتبقي |
|---|---|---|---|
| `perks.js`, `levelup` | `Progression.cpp` | ✅ | `perks_test`. |
| `relics.js`, `rebalance.js` | `Relics.cpp`, `RelicData.kt` | ✅ | |
| `evolutions.js` | `Game.h` (`kEvos`, `evolved`, `relicEvolution`), `EvoStrings.kt` | ✅ | |
| `companions.js`, `companionSkills.js`, `companionSfx.js`, `companionArt.js` | `Companions.cpp`, `Renderer.cpp`, `audio/*` | ✅ | `companions_test`. |
| `dash.js` | `Dash.cpp`, `DashButtonView.kt` | ✅ | `dash_test`. |
| `difficulty.js`, `ngplus.js` | `Enemies.cpp`, `NgPlus.kt` | ✅ | `difficulty_test`. |
| `extras.js` (قوى، ذهبي، أحداث) | `Extras.cpp` | ✅ | |
| `hazards.js`, `waveEvents.js`, `waveThemes.js` | `Hazards.cpp`, `Data.h`, `WaveThemes.cpp` | ✅ | |
| `weaponProcs.js`, `skinAbilities.js` | `WeaponProcs.cpp`, `SkinAbilities.cpp` | ✅ | |
| `meta.js` | `Meta.cpp`, `MetaStore.kt` | ✅ | `meta_test`. |
| `achievements.js` | `AchStore.kt`, `AchData.kt` | ✅ | |
| `save.js` | `RunSave.cpp`, `RunSaveStore.kt`, `SaveManager.kt` | ✅ | `runsave_test`؛ الأصل يحفظ score/biome ولا يوجدان في النواة. |
| `runSummary.js` | `Game.h` + `GameOverView.kt` | ✅ | |
| `juice.js`, `polish.js`, `vfx.js`, `lifeFX.js`, `flow.js` | `Fx.cpp`, `Renderer.cpp` | ✅ | `hitstop_test`. |
| `playerFX.js`, `playerSignature.js`, `realismFX.js` | `Renderer.cpp` | ✅ | لهب المحرك بند 54. |
| `biomebg.js`, `scenery.js` | `BiomeBgData.h`, `Renderer.cpp` | 🔶 | بُسِّطت بقرار المالك (بند 43). |
| `worldFX.js` (سُدُم/نجوم/مجمّعات نيون parallax، نبضات طاقة) | — | 🔶 | لا نظير مباشر؛ مغطّى جزئياً بالبيوم المبسَّط. قرار: يبقى مُبسَّطاً ما لم يطلب المالك العودة. |
| `audio.js`, `music.js`, `musicData.js`, `companionSfxData.js` | `audio/*`, `GameAudio.kt`, `MusicStyle.kt` | ✅ | `audio_test`, `music_test`؛ تأكيد جهاز لموسيقى القوائم (بند 10). |
| `i18n*.js`, `*I18n.js` | `*Strings.kt` (≈35 ملف) | 🔶 | 12 لغة في أغلب الشاشات؛ المتبقي: توست «قريباً» ورسالة تعذّر الإعلان (بند 15). لا أداة تتحقق تلقائياً من اكتمال المفاتيح (`OPEN_TASKS_A` §2). |
| `playGames.js`, `playGamesIds.js` | `PlayGamesBridge.kt`, `PlayGamesIds.kt` | ✅ | فتح الإنجازات/الصدارة انظر §4. |

## 3) الرسوميات والشخصيات

| ملف الأصل | النظير Native | الحالة | ملاحظات / المتبقي |
|---|---|---|---|
| `core/skinRenderers.js` | `art/ShipArt.cpp` | ✅ | `art_test`. |
| `entities/enemyRealistic.js`, `enemyVisuals.js` | `art/EnemyArt.cpp`, `Renderer.cpp` | 🔶 | جرد شامل مقابل الأصل لم يُنجَز (بند 1). |
| `entities/bossArt.js`, `bossRealistic.js` | `art/Canvas2D.h`, `Renderer.cpp` | 🔶 | كذلك (بند 1). |
| `entities/enemyHD.js` (تمريرة HD + حركة خاصة لكل نوع) | `tools/spritegen` (إضاءة SDF مخبوزة) | 🔶 | الإضاءة المخبوزة مكافئة تقريباً؛ **حركة كل نوع الإضافية** (عين نابضة، صور لاحقة حرارية، أجنحة السرب…) لم تُقارَن. |

## 4) الواجهات (`ui/`)

| ملف الأصل | النظير Native | الحالة | ملاحظات / المتبقي |
|---|---|---|---|
| `hud.js`, `hudRim.js`, `enemyPointer.js` | `InGameHudView.kt` | ✅ | |
| `menu.js`, `loading.js` | `NativeMenuView.kt`, `NativeLoadingView.kt` | ✅ | |
| `shop.js`, `relicsUI.js`, `companionsUI.js` | `NativeShopView.kt` | 🔶 | أيقونات متجهية بدل الإيموجي، شارة «!» (بند 19). |
| `info.js`, `infoBossDescriptions.js` | `NativeInfoView.kt` | 🔶 | صور سبرايت لعناصر القصة (بند 18). |
| `settings.js`, `controlsHelp.js` | `NativeSettingsView.kt`, `ControlsDevices.kt` | 🔶 | ينتظر مقارنة لقطة (بنود 16، 40، 52). |
| `daily.js`, `dailyChallengeUI.js` | `NativeDailyView.kt`, `NativeChallengeView.kt` | 🔶 | نُقلت حرفياً (بند 66)؛ تحقق بصري على جهاز. |
| `achievementsUI.js`, `stats.js`, `languageSelect.js`, `storyPanel.js`, `storyLoadout.js`, `storyResult.js`, `gameover.js`, `exitGame.js`, `levelup.js`, `weaponSelect.js`, `ngPlusUI.js` | `NativeAchievementsView`, `NativeStatsView`, `NativeLanguageView`, `NativeStoryView`, `StoryLoadoutView`, `StoryResultView`, `GameOverView`, `ExitConfirmView`, `MainActivity.kt`, `NgPlus.kt` | ✅ | الشكل ينتظر لقطات المالك. |
| `ads.js`, `core/admob.js` | `AdsBridge.kt` | 🔶 | مقارنة حدود التكرار والإنعاش بجهاز (بند 20). |
| `core/iap.js` | `BillingBridge.kt` | 🔶 | تعريف المنتجات في Play Console واختبار شراء (بند 21). |
| `playGamesUI.js` (زرّا Play Games في القائمة: الإنجازات + لوحة الصدارة) | `PlayGamesBridge.showAchievements/showLeaderboard` | ❌ | الدالتان موجودتان في الجسر **ولا يستدعيهما أي كود**؛ لا أزرار في القائمة. |
| `adHelper.js` (زر مساعد الإعلانات: هدية شظايا، تعزيز الجولة ×1.5، مضاعفة شظايا الجولة؛ حدّ 8/يوم وتبريد 5ث) | — | ❌ | غير منقول إطلاقاً (الموجود فقط باقات الإعلانات في المتجر `AdPackStore`). |
| `hudCustomizer.js`, `hudLayoutMode.js` (تخصيص موضع/حجم/شفافية كل عنصر + حجم/موضع صف البطاقات أفقياً) | — (فقط `buttonsSize`/`buttonsOpacity` عامّان) | ✅ (ملغى بقرار المالك 2026-12-08) | غير منقول عمداً: لا محرّر HUD ولا خيارات حجم/موضع بطاقات الوضع الأفقي. |
| `testGrant.js` | — | ✅ (لا يُنقل) | أداة اختبار يطلب الأصل حذفها قبل النشر. |

## 5) خطة نقل ما لم يُنقل (بالأولوية)

1. **(B) أزرار Play Games في القائمة** — أصغر المهام: زرّان في `NativeMenuView.kt` يستدعيان `PlayGamesBridge.showAchievements/showLeaderboard` (مع محاولة `signIn` أولاً وقفل الضغط المتكرر كما في `playGamesUI.js`)، يظهران فقط حيث تتوفر الخدمة. يتطلب مفاتيح Play Console.
2. **(B) مساعد الإعلانات `adHelper.js`** — زر في القائمة ونافذة بثلاثة خيارات، فوق `AdsBridge.showRewarded`، حدّ يومي 8 وتبريد 5ث، تعزيز ×1.5 يُخزَّن ويُطبَّق على شظايا الجولة التالية (`payRunShards`)، ومضاعفة شظايا الجولة بعد الخسارة. يلزم نصوص 12 لغة من `adh_*` في الأصل.
3. **(B) تخصيص واجهة اللعب `hudCustomizer.js`/`hudLayoutMode.js`** — الأكبر (≈600 سطر): وضع تحرير بسحب كل عنصر وتغيير حجمه وشفافيته مع حفظ مستقل للعمودي والأفقي، وخيارات الحجم/الموضع لصف البطاقات أفقياً. يحتاج قرار المالك أولاً هل يُنقل كما هو أم يُكتفى بما في الإعدادات.
4. **(C) `enemyHD` — الحركة الخاصة لكل نوع** — مقارنة بصرية مع الأصل ثم نقل ما يغيب (يُدمج مع بند 1).
5. **(C) أداة فحص ترجمات** — تتحقق من وجود كل مفتاح في اللغات الـ12 وتطابق الجداول المولَّدة مع `i18n*.js` (`OPEN_TASKS_A.md` §2).
6. **(قرار مالك) `worldFX.js`** — تبقى مُبسَّطة (بند 43) أو تُعاد جزئياً.

> البنود 1–3 تُسجَّل كبنود جديدة في `OWNER_REVIEW_PLAN.md` (74–76) لتتبعها.
