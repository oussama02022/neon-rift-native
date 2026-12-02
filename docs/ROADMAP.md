# Neon Rift → Native C++ — خطة العمل وتقسيم المسارات

اللعبة الأصلية: ~64,000 سطر JS (في `neon-rift.zip`). الهدف: نسخة Android native كاملة (C++ / OpenGL ES 3) للنشر على Google Play.

## قواعد التعاون (اقرأها أولاً)
- يوجد **مسارا عمل منفصلان** (A و B). لكل مسار ملفاته الخاصة، **لا يعدّل أحدهما ملفات الآخر**.
- كل خطوة تُنجز تُسجَّل في قسم «سجل العمل» أسفل هذا الملف (تاريخ، مسار، ماذا تغيّر، ما الذي بقي).
- كل مسار يعمل في فرعه: `dev/core` (A) و `dev/ui` (B)، ويدمج في `native-core` عبر PR بعد نجاح CI.
- إن احتاج مسار شيئاً من الآخر: يكتبه في «طلبات بين المسارين» ولا يعدّل الملف بنفسه.
- التحقق قبل كل دفع: `g++ -std=c++17 -Wall -Wextra -Igame tests/sim_test.cpp game/Game.cpp game/Fx.cpp` ثم تشغيل الاختبار، ونجاح CI.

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
3. ⬜ ندرة الترقيات (common..legendary) + الـ perks التسع + النووي.
4. ⬜ 20 نمط هجوم للزعماء (أصولها `boss_0..19`)، dash مع مناعة، ثم بقية الأسلحة الثانوية.
5. ⬜ المرافقون (12) بمهاراتهم + الـ relics + التطورات.
6. ⬜ المستويات (20) والأوضاع وكل منطق التحديات (المحاكاة فقط، بلا واجهة).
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
- 2026-12-02 — B: إيقاف مؤقت (زر HUD + شاشة PauseView + زر الرجوع + إيقاف تلقائي عند مغادرة التطبيق، يحترم إعداد `autoPause`)، إعدادات داخل اللعب، ترجمة game over والترقية بالـ12 لغة (`UpgradeI18n.kt` مولَّد من `upg_<id>_name/desc` الأصلية). الإيقاف حالياً عبر `GameView.onPause()` (يجمّد حلقة الرسم والمحاكاة)؛ **طلب A:** `nativePause(Boolean)` لإيقاف حقيقي للمحاكاة مع بقاء الرسم. **بقي في B:** HUD (شريط XP/الزعيم/مؤقتات)، الحفظ والـ meta، المتجر، التحدي اليومي…
- 2026-12-02 — B: شاشة الإعدادات الأصلية (صوت/رسم/تحكم/عام) بتمرير ومنزلقات وRTL، `SettingsStore.kt`، `MenuStrings` موسّع (نصوص الإعدادات بالـ12 لغة من `settingsI18n/musicI18n/…`)، زر رجوع النظام يعود للقائمة. **للمسار A:** مفاتيح `SettingsStore` المتاحة لكم عند الحاجة: `vibration`, `dashAuto` (داش تلقائي), `difficulty` (normal/hard/nightmare), `controlType`, `joyPos`, `directSensitivity`, `buttonsOpacity/Size`, `fpsCap`, `gfxResolution` — اطلبوا في «طلبات بين المسارين» تمريرها عبر JNI.
- 2026-12-02 — B: نقل شاشات الواجهة المطابقة للأصل إلى `dev/ui`: `NativeLanguageView`, `NativeMenuView`, `NativeLoadingView` (صاعقة بالمركز، عنوان فرعي عربي، شريط RTL), `NeonUi/NeonIcons/NeonIconData` (رسم أيقونات SVG الأصلية بالكود), `MenuStrings` (12 لغة). تصحيح `AndroidManifest`: عمودي فقط `sensorPortrait` (كان landscape). حفظ أفضل موجة. **بقي في B:** الإعدادات، pause، HUD، ترجمة شاشتي الترقية/game over، الحفظ والمتجر…
- 2026-12-02 — A: رسم sprites للأعداء والزعماء واللاعب عبر atlas واحد (6×6) يبنيه Kotlin، مع بقاء الأشكال كبديل عند الفشل. تقسيم الخطة إلى مسارين.
- 2026-12-02 — A: أصول الموسيقى والمؤثرات + `GameAudio.kt` + `Fx::sfx` bits + `nativeSfx()`؛ موسيقى الزعيم تلقائياً.
- 2026-12-01 — A: ترقيات مؤقتة، أعداء healer/ghost/elite/dasher/minelayer/vortex/lancer/hive، game over، إصلاح وحدات الحركة.
- 2026-11-30 — A: ترقيات دائمة ومنحنى XP والمستويات، biomes، رصاص لكل سلاح، جسيمات واهتزاز.
- سابقاً: هيكل Android + شاشة التحميل/اللغة/القائمة + CI.
