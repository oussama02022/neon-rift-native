# Neon Rift → Native C++ — خطة العمل وتقسيم المسارات

اللعبة الأصلية: ~64,000 سطر JS (في `neon-rift.zip`). الهدف: نسخة Android native كاملة (C++ / OpenGL ES 3) للنشر على Google Play.

## قواعد التعاون (اقرأها أولاً)
- يوجد **مسارا عمل منفصلان** (A و B). لكل مسار ملفاته الخاصة، **لا يعدّل أحدهما ملفات الآخر**.
- كل خطوة تُنجز تُسجَّل في قسم «سجل العمل» أسفل هذا الملف (تاريخ، مسار، ماذا تغيّر، ما الذي بقي).
- كل مسار يعمل في فرعه: `dev/core` (A) و `dev/ui` (B)، ويدمج في `native-core` عبر PR بعد نجاح CI.
- إن احتاج مسار شيئاً من الآخر: يكتبه في «طلبات بين المسارين» ولا يعدّل الملف بنفسه.
- التحقق قبل كل دفع: `g++ -std=c++17 -Wall -Wextra -Igame tests/sim_test.cpp game/Game.cpp game/Fx.cpp` ثم تشغيل الاختبار، ونجاح CI.

## قاعدة الدمج (إلزامية لكلا المسارين — بعد كل خطوة منجزة)
هدفها: أن يخرج بعد كل خطوة **APK واحد** فيه عمل المسارين معاً ليجرّبه صاحب المشروع.
1. `git fetch origin` ثم `git merge origin/native-core` في فرعك (`dev/core` أو `dev/ui`) — لجلب عمل المسار الآخر. حلّ أي تعارض بحفظ الطرفين (تعارض الملفات المشتركة مثل `MainActivity.kt` و`ROADMAP.md` يُحلّ بإبقاء الكتلتين).
2. شغّل الاختبار/البناء محلياً، وسجّل خطوتك في «سجل العمل».
3. ادفع فرعك، ثم ادفع نفس الالتزام إلى `native-core`: `git push origin HEAD:native-core` (إن رُفض الدفع فاعمل الخطوة 1 مجدداً).
4. انتظر نجاح CI على `native-core`، ثم أبلغ صاحب المشروع برابط التشغيل (Actions → آخر تشغيل على `native-core` → الملف `neon-rift-native-debug`).
لا تعِد كتابة التاريخ المنشور (لا force-push/rebase)، ولا تضف أي إشارة إلى أدوات الذكاء الاصطناعي في الملفات أو الرسائل.

## ملكية الملفات
| المسار A — النواة واللعب والرسم (C++) | المسار B — الواجهة والبيانات والنشر (Kotlin/موارد) |
|---|---|
| `app/src/main/cpp/**` كاملاً | `app/src/main/java/**` ما عدا `NativeGameView.kt` |
| `NativeGameView.kt` (الجسر + الـ atlas) | `app/src/main/res/**`, `AndroidManifest.xml`, `build.gradle.kts` |
| `tests/sim_test.cpp` | `.github/workflows/**`, ملفات الإصدار والتوقيع |
| `game/Data.h` (بيانات اللعب) | ملفات الترجمة والنصوص، الحفظ، المتجر |

## مسار A — النواة (يعمل عليه المطوّر الأول)
1. ✅ نواة المحاكاة، 18 نوع عدو، زعيم أساسي، ترقيات دائمة/مؤقتة، مؤثرات biomes، رصاص مميز، جسيمات.
2. ✅ صوت (bits تُرسل لـ Kotlin)، ✅ رسم الـ sprites عبر atlas واحد.
3. ✅ ندرة الترقيات (55/28/13/4) ✅ perks: streak/brainchip/plating/adrenaline/surge/orbmagnet/luck/blades — ⬜ scavenger (يحتاج قوى تسقط من الأعداء) + النووي.
4. ✅ أنماط هجوم الزعماء (20 زعيماً × 11 نمطاً)، ✅ dash بمناعة 2ث وتبريد 10ث — ✅ تأثيرات الأسلحة الـ12 (حرق/تجميد/صاروخ/ارتداد/سلسلة/سرب/قنبلة عنقودية/صدع).
5. ✅ التطورات الـ12 (سلاح + relic، `kEvos`/`Game::evolved`) ✅ الـ relics (30 قطعة، `kRelics` + `nativeSetRelics(ids)`) — ⬜ التطورات (evolutions) والنووي؛ ✅ مهارات المرافقين (firefly يخترق، bat/wolf يشفيان، frost يبطّئ، mortar انفجار، + الموجودة) — ⬜ اختيار المرافق من الواجهة (B)؛ المرافقون (12) بمهاراتهم + الـ relics + التطورات.
6. ✅ وضع القصة (200 مرحلة، 20 فصلاً، زعيم كل 10، نخبة كل 10-1، نجوم 1–3) — ⬜ التحدي اليومي، NG+، أنواع أعداء القصة الخاصة (grunt/ranger/…)، حدث الموجات الخاصة.
7. ⬜ أداء: رسم instanced، حدود الجسيمات، قياس FPS على أجهزة ضعيفة.

## مسار B — الواجهة والنشر (يعمل عليه المطوّر الثاني)
1. 🟨 نظام نصوص ولغات (✅ `MenuStrings.kt` للقائمة/اللغة بالـ12 لغة، ✅ أيقونات SVG الأصلية `NeonIcons`؛ ⬜ بقية النصوص، RTL، خط): 12 لغة (ar/en/fr/es/…) من `js/i18n` في الأصل، RTL، خط مناسب.
2. 🟨 القائمة الرئيسية (✅ مطابقة للأصل: `NativeMenuView`) + اختيار اللغة (✅ `NativeLanguageView`) + التحميل (✅). ✅ الإعدادات (`NativeSettingsView`: 4 تبويبات كالأصل، تُحفظ في `SettingsStore`، الصوت/الموسيقى/المستويات تُطبَّق فوراً عبر `GameAudio.applySettings`)، ✅ إيقاف مؤقت (`PauseView` + أزرار HUD `HudButtonsView`: إيقاف/إعدادات، زر الرجوع، إيقاف تلقائي عند مغادرة التطبيق) (pause) تستدعي `NativeGameView.pause()`.
3. 🟨 ترجمة شاشتي الترقية و game over (✅ نصوص `UpgradeI18n.kt` + `MenuStrings` بالـ12 لغة؛ الترقيات الجديدة بلا نص أصلي تعود لـ`UpgradeStrings`) + HUD (مؤقتات القوى المؤقتة، شريط XP، شريط الزعيم).
4. ⬜ الحفظ والـ meta (عملة، ترقيات دائمة، إنجازات) بـ DataStore/SharedPreferences.
5. ⬜ المتجر واختيار السلاح/المرافق/الشخصية، شاشة اختيار المستوى.
6. ⬜ التحدي اليومي، Google Play Games (لوحة صدارة)، الإعلانات، الفوترة.
7. ⬜ الإصدار: أيقونة، splash، توقيع، AAB، سياسة الخصوصية، workflow للـ release.

## طلبات بين المسارين
- (B → A) إعدادات تحتاج دعماً من النواة لاحقاً: `fpsCap` (30/60)، `gfxResolution` (دقة الرسم)، `difficulty` (مضاعفات صحة/سرعة/ضرر الأعداء 1/1.35/1.8)، `dashAuto`، `controlType/joyPos/directSensitivity/buttonsSize/opacity` (ستنتقل عبر `NativeGameView` عند توفر JNI).
- (B → A) واجهة JNI مطلوبة: `nativePause(Boolean)`، `nativeSetWeapon(id)`، `nativeSetCompanion(id)`، `nativeStartLevel(n)`. A يضيفها ويسجّلها هنا.
- (A → B) نصوص الترقيات الجديدة تُضاف إلى `UpgradeStrings.kt` عند ظهور ترقية جديدة في `Data.h`.

## سجل العمل (أحدث أولاً)
- 2026-12-02 — A: **مقياس العالم**: صارت المحاكاة والرسم بوحدات dp (= px الأصلية) عبر `Game::resize`/`touch` (كانت بالبكسل الحقيقي فتبدو الشخصية والأعداء صغيرة جداً على الشاشات الكثيفة). حُجّمت sprites اللاعب/الأعداء/الزعماء. مسؤولية مظهر اللعب داخل المشهد (حجم/كاميرا/رسم) = المسار A؛ مسؤولية الشاشات والنوافذ (قوائم/HUD/إعدادات) = المسار B.
- 2026-12-02 — A: تطورات الأسلحة الـ12 (`kEvos` في Data.h، `Game::evolved(w)`): ضرر ×1.5 + تأثير إضافي لكل واحد (انفجار/سحب/اختراق/إعدام…) عند تجهيز relic المناسب. **B:** عرض «سلاح متطور» في شاشة الإحصاء/المتجر يقرأ `kEvos` (الفهارس نفسها).
- 2026-12-02 — A: وضع القصة في `Game::startStory(level)` + `finishStory()` + `restart()` (يعيد نفس المرحلة)؛ JNI: `nativeStartStory(level)` و`nativeStartEndless()`؛ `nativeStats()` صار 12 قيمة (+ storyLevel, storyWon, storyStars). **B:** لوحة اختيار المرحلة (من `storyProgress` المحفوظ) تستدعي `startStory`، وشاشة النتيجة بالنجوم حين `storyWon=1`، ثم تفتح المرحلة التالية. فتح المراحل والحفظ عندك.
- 2026-12-02 — A: الـ relics: جدول `kRelics` في Data.h (فهرسة بترتيب config.js) و`Game::equipRelics` و`nativeSetRelics(IntArray)`. تؤثر على HP/ضرر/سرعة/معدل/مغناطيس/حرجة/تقليل ضرر/تجدد/XP/رصاص متعدد/اختراق/انفجار/تجميد/مص دماء/توجيه/سرعة رصاص/غضب. (B: شاشة المتجر/التجهيز تستدعيها بفهارس القطع المجهّزة؛ shardBonus يقرؤه B من `kRelics` بنفسه.)
- 2026-12-02 — A: `Game::weaponHit` لتأثيرات الأسلحة الثانوية، `Enemy::burn`، `Game::setSecondary(idx)` (يستعملها اختيار السلاح لاحقاً — B: تحتاج `nativeSetWeapon`، أضيفها عند الطلب).
- 2026-12-02 — A: 8 perks في `Game` (enum `UpgradeId` صار 24)، الشفرات تُرسم وتؤذي، حدّ الضرر عبر `update()`؛ أضفت نصوصها في `UpgradeStrings.kt` (ar/en فقط — B: بقية اللغات).
- 2026-12-02 — A: مهارات المرافقين في `Game::updateCompanion` (+ `Enemy::slow` للتبريد، توهج جليدي في الرسم) واختبار يمرّ على الـ12. (B: تحتاج شاشة اختيار المرافق → `nativeSetCompanion(id)`، سأضيفها عند الطلب.)
- 2026-12-02 — A: `Game::bossAttack()` (أنماط 0–9، 12، 15، 19 بوحدات العالم) + `bossAimedVolley`؛ `Game::dash()` مع مناعة ومحاكاة إطارات i-frames؛ JNI: `nativeDash()` و`nativeDashCooldown()`؛ اختبار لكل الزعماء. أضفت زر «DASH» مؤقتاً في `MainActivity.kt` (**B**: انقله لواجهتك وحسّنه؛ وطلب الإيقاف المؤقت ما زال لك).
- 2026-12-02 — A: ندرة الترقيات: `Game::eff(id)` = المستوى + مكافأة الندرة، `choiceRarity[3]`؛ `nativeChoices()` صار يرجع ثلاثيات (id, level, rarity)؛ بطاقة الترقية تتلوّن بالندرة. (B: نصوص الندرة بكل اللغات في UpgradeStrings/واجهتك.)
- 2026-12-02 — B: إيقاف مؤقت (زر HUD + شاشة PauseView + زر الرجوع + إيقاف تلقائي عند مغادرة التطبيق، يحترم إعداد `autoPause`)، إعدادات داخل اللعب، ترجمة game over والترقية بالـ12 لغة (`UpgradeI18n.kt` مولَّد من `upg_<id>_name/desc` الأصلية). الإيقاف حالياً عبر `GameView.onPause()` (يجمّد حلقة الرسم والمحاكاة)؛ **طلب A:** `nativePause(Boolean)` لإيقاف حقيقي للمحاكاة مع بقاء الرسم. **بقي في B:** HUD (شريط XP/الزعيم/مؤقتات)، الحفظ والـ meta، المتجر، التحدي اليومي…
- 2026-12-02 — B: شاشة الإعدادات الأصلية (صوت/رسم/تحكم/عام) بتمرير ومنزلقات وRTL، `SettingsStore.kt`، `MenuStrings` موسّع (نصوص الإعدادات بالـ12 لغة من `settingsI18n/musicI18n/…`)، زر رجوع النظام يعود للقائمة. **للمسار A:** مفاتيح `SettingsStore` المتاحة لكم عند الحاجة: `vibration`, `dashAuto` (داش تلقائي), `difficulty` (normal/hard/nightmare), `controlType`, `joyPos`, `directSensitivity`, `buttonsOpacity/Size`, `fpsCap`, `gfxResolution` — اطلبوا في «طلبات بين المسارين» تمريرها عبر JNI.
- 2026-12-02 — B: نقل شاشات الواجهة المطابقة للأصل إلى `dev/ui`: `NativeLanguageView`, `NativeMenuView`, `NativeLoadingView` (صاعقة بالمركز، عنوان فرعي عربي، شريط RTL), `NeonUi/NeonIcons/NeonIconData` (رسم أيقونات SVG الأصلية بالكود), `MenuStrings` (12 لغة). تصحيح `AndroidManifest`: عمودي فقط `sensorPortrait` (كان landscape). حفظ أفضل موجة. **بقي في B:** الإعدادات، pause، HUD، ترجمة شاشتي الترقية/game over، الحفظ والمتجر…
- 2026-12-02 — A: رسم sprites للأعداء والزعماء واللاعب عبر atlas واحد (6×6) يبنيه Kotlin، مع بقاء الأشكال كبديل عند الفشل. تقسيم الخطة إلى مسارين.
- 2026-12-02 — A: أصول الموسيقى والمؤثرات + `GameAudio.kt` + `Fx::sfx` bits + `nativeSfx()`؛ موسيقى الزعيم تلقائياً.
- 2026-12-01 — A: ترقيات مؤقتة، أعداء healer/ghost/elite/dasher/minelayer/vortex/lancer/hive، game over، إصلاح وحدات الحركة.
- 2026-11-30 — A: ترقيات دائمة ومنحنى XP والمستويات، biomes، رصاص لكل سلاح، جسيمات واهتزاز.
- سابقاً: هيكل Android + شاشة التحميل/اللغة/القائمة + CI.
