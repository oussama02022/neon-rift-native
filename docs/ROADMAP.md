# Neon Rift → Native C++ — خطة العمل وتقسيم المسارات

اللعبة الأصلية: ~64,000 سطر JS (في `neon-rift.zip`). الهدف: نسخة Android native كاملة (C++ / OpenGL ES 3) للنشر على Google Play.

## قواعد التعاون (اقرأها أولاً)
- يوجد **مسارا عمل منفصلان** (A و B). لكل مسار ملفاته الخاصة، **لا يعدّل أحدهما ملفات الآخر**.
- كل خطوة تُنجز تُسجَّل في قسم «سجل العمل» أسفل هذا الملف (تاريخ، مسار، ماذا تغيّر، ما الذي بقي).
- 2026-12-03 — B: أيقونات الأصل بدل الإيموجي: استخرجت مكتبة `NEON_ICONS` كاملة (189 أيقونة) وجدول `emojiIcons.js` (145 رمزاً بألوانها) إلى `NeonIconAll`/`EmojiIcons`؛ المتجر والإنجازات والمعلومات والتحدي والقصة والمكافآت ترسم الآن أيقونات SVG نيون كما في الأصل. (B → A): نقاط خضراء في الـHUD تتداخل مع زرّي الإيقاف/الإعدادات أعلى اليسار، وخط أزرق أفقي وسط الشاشة (يبدو شريط الـXP/زعيم من رسم الـcore) — تحقق إن كانا مقصودين وإلا انقلهما.
- 2026-12-03 — B: توقيع debug ثابت (`app/debug.keystore`) كي يُثبَّت كل بناء جديد فوق السابق (كان كل بناء يُوقَّع بمفتاح عشوائي فيفشل التحديث ويبقى القديم). إصلاح عنوان القائمة (كان مزاحاً). **ملاحظة للمستخدم: أول مرة بعد هذا التغيير يجب حذف النسخة القديمة قبل التثبيت.**
- 2026-12-03 — B: لقطات واجهة آلية: اختبار `ScreenshotTest` (Robolectric) يرسم كل شاشات المسار B إلى PNG بقياس 360×780dp، وخطوة CI «Render native UI screens» ترفع المخرجات كـartifact باسم `neon-rift-screens` (لا تُفشل البناء). للمقارنة البصرية مع الأصل بلا جهاز.
- 2026-12-03 — B: مراجعة مطابقة مع نسخة الأصل (zip الجديد مطابق بايت ببايت للسابق): اقتصاد الشظايا صار بمعادلات الأصل — اللانهائي: 0.5 لكل موجة بعد الأولى + (4 + 0.25×الموجة) لكل زعيم (كل 5 موجات)، القصة: ⌊(5+الفصل)/2⌋ عند فوز المرحلة فقط، × مضاعف «حصاد الشظايا» (+5%/مستوى)؛ المكافأة اليومية بتقريب `Math.round` كالأصل. ما تبقّى غير مطابق (يحتاج الـcore): غنائم الشظايا أثناء اللعب (extras: عملات `coins` وقتل الزعيم).
- 2026-12-03 — B: تجهيز الإصدار: أيقونة تطبيق تكيفية (صاعقة نيون)، توقيع الإصدار من متغيرات البيئة في `build.gradle.kts`، سير عمل يدوي `release.yml` يبني AAB+APK موقّعين، ودليل `docs/RELEASE.md` (المفتاح، الأسرار، Play Console). الإعلانات لاحقاً.
- 2026-12-03 — B: شاشة التحدي اليومي `NativeChallengeView` + `ChallengeStore` مربوطة بـ`startDaily(seed)` من A (المغيّر = seed % 5، بذرة اليوم yyyymmdd): بطاقة المغيّر، أفضل موجة اليوم، زر بدء، ومكافأة شظايا مرة يومياً عند بلوغ الموجة 3. ملاحظة: نصوص المغيّرات الخمسة كتبتها بالعربية/الإنجليزية لأن الأصل يستخدم تحديات مختلفة (6 أنواع)؛ تبقى الأنواع الأصلية خارج النطاق.
- 2026-12-02 — B: تبويب الرفقاء في المتجر: 12 رفيقاً (أسعار الأصل 400–4500، ترجمات 12 لغة) شراء واختيار رفيق واحد؛ `CompStore` + `CompData` (بنفس ترتيب `kCompanions`). (B → A): أحتاج `NativeGameView.setCompanion(index: Int)` (-1 = بدون) ليُطبَّق المرافق المختار؛ الاختيار الحالي من `CompStore.activeIndex(ctx)`.
- 2026-12-02 — B: تبويب الآثار في المتجر يعمل: 30 أثراً (أسعار 100/300/700/1500 كالأصل، 3 خانات تجهيز) `RelicStore` + `RelicData`، والمجهَّزة تُمرَّر إلى الـcore عبر `setRelics()` عند بدء كل جولة. (B → A): الأثر `r_warlord` موجود في الأصل (legendary، 1500) وغير موجود في `kRelics`؛ أضفه إن أردت وسأضيفه للواجهة.
- 2026-12-02 — B: قاعدة المعلومات `NativeInfoView` + `InfoData` (مولّد): 18 عدواً و20 زعيماً بأسماء وأوصاف 12 لغة ونمط الهجوم. (B → A): التحديات اليومية (`dailyChallenge.js`: 6 أنواع + مُعدِّلات) محرك لعب مستقل ويحتاج دعماً من الـcore (`startChallenge(type, params)` + حالة النتيجة)؛ الواجهة فقط ستكون لدي بعد توفره.
- 2026-12-02 — B: المكافآت اليومية `NativeDailyView` + `DailyStore` + `DailyStrings` (دورة 28 يوماً بمكافآت الأصل مقسومة على 2، انتظار 24 ساعة، سلسلة +3% لكل يوم حتى 30%، عدّاد تنازلي). الاسترداد بالإعلانات مؤجل حتى مرحلة الإعلانات.
- 2026-12-02 — B: شاشة الإنجازات `NativeAchievementsView` + `AchStore` + `AchData` (مولّد من config.js): 46 إنجازاً (موجات/قتلى/شظايا/قصة/نجوم) بشريط تقدّم واستلام شظايا (نصف المكافأة كالأصل). إنجازات الزعماء والأسلحة والخاصة مؤجلة. (B → A): عدّاد قتل الزعماء وقتل كل سلاح يحتاجان عدّادات من الـcore (`nativeRunStats`).
- 2026-12-02 — B: شاشة القصة `NativeStoryView` (20 فصلاً × 10 مراحل، مرحلة الزعيم كل عاشرة، نجوم، قفل حتى فوز المرحلة السابقة) + `StoryStore`؛ زر القصة في القائمة يشغّل `startStory(level)` والتقدّم يُسجَّل من `stats()[10..11]`. `startGame(story)` يستدعي `startEndless()` للانهائي. (B → A): شاشة نتيجة القصة (فوز/نجوم) تحتاج علماً واضحاً عند الفوز؛ حالياً تُعرض شاشة game over نفسها.
- 2026-12-02 — B: HUD داخل اللعب `InGameHudView` (شريط XP علوي، شريط HP مع الأرقام، شارات المستوى/الموجة/القتلى، RTL) من `stats()`. (B → A): شريط الزعيم ومؤقتات القوى تحتاج `nativeBossInfo()` (hp/maxHp/name) و`nativePowerups()` (id, ثواني متبقية).
- 2026-12-02 — B: شريحة الصعوبة في القائمة تعرض الصعوبة المحفوظة وتتبدّل (عادي ← صعب ← كابوس) وتُحفظ في `SettingsStore`.
- 2026-12-02 — B: متجر الترقيات الدائمة (B4): `NativeShopView` مطابق للأصل (رأس + شظايا + 6 تبويبات + 19 ترقية بأسعارها وترجماتها الـ12)، `MetaStore` (شظايا ومستويات في SharedPreferences)، `MetaData` مولّد من meta.js. تُمنح شظايا عند نهاية الجولة. تبويبات الأسلحة/الأشكال/الآثار/الرفقاء/الشظايا معلّمة «قريباً». (B → A): تأثير الترقيات (vitality/precision/agility/wisdom/magnet/range/...) يحتاج `nativeSetMeta(int[] levels)` ليقرأه الـcore؛ المستويات متاحة من `MetaStore.level(ctx,id)`.
- كل مسار يعمل في فرعه: `dev/core` (A) و `dev/ui` (B)، ويدمج في `native-core` عبر PR بعد نجاح CI.
- إن احتاج مسار شيئاً من الآخر: يكتبه في «طلبات بين المسارين» ولا يعدّل الملف بنفسه.
- التحقق قبل كل دفع (من جذر المستودع؛ نفس أوامر CI):
  ```
  bash tests/run.sh   # يبني ويشغّل كل اختبارات tests/ (sim, determinism, enemies, texture, audio, ogg)
  ```
  ثم نجاح CI. أي اختبار جديد في `tests/` يُضاف إلى `tests/run.sh` فقط (CI يستدعيه).

## قاعدة الدمج (إلزامية لكلا المسارين — بعد كل خطوة منجزة)
هدفها: أن يخرج بعد كل خطوة **APK واحد** فيه عمل المسارين معاً ليجرّبه صاحب المشروع.
1. `git fetch origin` ثم `git merge origin/native-core` في فرعك (`dev/core` أو `dev/ui`) — لجلب عمل المسار الآخر. حلّ أي تعارض بحفظ الطرفين (تعارض الملفات المشتركة مثل `MainActivity.kt` و`ROADMAP.md` يُحلّ بإبقاء الكتلتين).
2. شغّل الاختبار/البناء محلياً، وسجّل خطوتك في «سجل العمل».
3. ادفع فرعك، ثم ادفع نفس الالتزام إلى `native-core`: `git push origin HEAD:native-core` (إن رُفض الدفع فاعمل الخطوة 1 مجدداً).
4. انتظر نجاح CI على `native-core`، ثم أبلغ صاحب المشروع. يُنشر الـ APK تلقائياً في صفحة **Releases → latest** (ملف `neon-rift-native-debug.apk`)، وأيضاً كملف artifact في Actions.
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
3. ✅ ندرة الترقيات (55/28/13/4) ✅ perks: streak/brainchip/plating/adrenaline/surge/orbmagnet/luck/blades — ✅ النووي (مستوى 10+، شحن 6 لكل قتلة، حتى 3) — ⬜ scavenger (يحتاج قوى تسقط من الأعداء).
4. ✅ أنماط هجوم الزعماء (20 زعيماً × 11 نمطاً)، ✅ dash بمناعة 2ث وتبريد 10ث — ✅ تأثيرات الأسلحة الـ12 (حرق/تجميد/صاروخ/ارتداد/سلسلة/سرب/قنبلة عنقودية/صدع).
5. ✅ التطورات الـ12 (سلاح + relic، `kEvos`/`Game::evolved`) ✅ الـ relics (30 قطعة، `kRelics` + `nativeSetRelics(ids)`) — ⬜ التطورات (evolutions) والنووي؛ ✅ مهارات المرافقين (firefly يخترق، bat/wolf يشفيان، frost يبطّئ، mortar انفجار، + الموجودة) — ⬜ اختيار المرافق من الواجهة (B)؛ المرافقون (12) بمهاراتهم + الـ relics + التطورات.
6. ✅ وضع القصة (200 مرحلة، 20 فصلاً، زعيم كل 10، نخبة كل 10-1، نجوم 1–3) — ✅ قائمة أعداء مستقلة لكل فصل (`kChapterEnemies`) — ✅ التحدي اليومي (5 مغيّرات، `startDaily(seed)`) ✅ NG+ (`startStory(level, ngPlus)`).
7. ✅ أداء: حدود (700 جسيم، 1400 رصاصة، حد أعداء) ورسم batched بـ VBO واحد — ⬜ قياس FPS على جهاز حقيقي (بانتظار ملاحظات صاحب المشروع).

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
- 2026-12-03 — A: **عالم غير محدود + كاميرا تتبع اللاعب** كالأصل (لا حدود للشاشة؛ `Renderer::toPx` يطرح موقع اللاعب)، ومن يبقى بعيداً جداً من الأعداء/الزعيم يُعاد وضعه على حلقة الظهور؛ رصاص يُحذف بعيداً عن اللاعب. الاختبارات تُمرّر اللمس بالبكسل الحقيقي.
- 2026-12-02 — A: مراجعة مطابقة آلية للأصل (`docs/PARITY.md`): الأعداء والأسلحة و BASE مطابقة 100%. أضفت الناقص: ترقية thorns و double pick، وضمان بطاقة نادرة على الأقل كل 5 مستويات. الفرق المتبقي الأهم: **الكاميرا** (الأصل عالم غير محدود).
- 2026-12-02 — A: بطاقات ترقية النووي (`nukedmg/nukeradius/nukerate/nukecharges`، تظهر بعد المستوى 10 فقط) مع نصوص ar/en (B: بقية اللغات)، وتأثير relic السلسلة (`RB_CHAIN`). الأرقام من الأصل: ضرر 230→550، نصف قطر 280→450، حتى 3+2 شحنات.
- 2026-12-02 — A: التحدي اليومي `Game::startDaily(seed)` — المغيّر = seed % 5 (مدفع زجاجي/سرب/مدرّع/سريع/هش مع تجدد) — و NG+ (`startStory(level, ng)`: +50% صحة، +30% ضرر، +10% سرعة لكل دورة). **B:** زر «التحدي اليومي» يمرّر `yyyymmdd`، ومفتاح NG+ بعد إنهاء المرحلة 200، وحفظ النتائج عندك.
- 2026-12-02 — A: إصلاح عاجل: بعد تحويل العالم إلى dp كان `glViewport` يأخذ أبعاد dp فتظهر اللعبة في ربع الشاشة؛ صار يأخذ البكسل الحقيقي (`nativeResize`).
- 2026-12-02 — A: النووي: `Game::nuke()` (نصف قطر 280، ضرر 230، يمسح رصاص الأعداء)، JNI `nativeNuke()`/`nativeNukeState()`؛ زر ☢ مؤقت في `MainActivity.kt` فوق زر الاندفاع (**B:** انقله لواجهتك). بطاقات ترقية النووي (damage/radius/rate/charges) لم تُضف بعد.
- 2026-12-02 — A: كل فصل من الـ20 له قائمة أعدائه الخاصة (`kChapterEnemies` في Data.h، مأخوذة من storyConfig.js ومحوّلة لأنواع الأعداء الأصلية الموجودة).
- 2026-12-02 — A: حد 1400 رصاصة (تُحذف الأقدم من رصاص الأعداء أولاً).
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

- Track A: ground power-up drops (14 kinds, weights/effects as original extras.js), temp powers no longer level-up cards, scavenger perk, pickup/shield rendering, frozen enemies/boss, tests.
- Track A: 10 story-only enemy types with original stats and exact 20-chapter rosters (storyConfig.js), behaviors mapped via behaviorOf(), tests (all types stay finite, never spawn in endless).
- Track A: sorcerer homing bolts (Bullet::seek) + test.
- Track A: random wave events (waveEvents.js: rush/elite/horde/surround/bounty/supply) in endless — sim + clear reward + JNI `NativeGameView.nativeWaveEvent()` (index -1..5, ids in kWaveEvents). **For Track B:** declare `external fun nativeWaveEvent(): Int` and show a banner (ids → strings `we_<id>`, colors in Data.h) when the value changes to >= 0.
- Release signing: `app/build.gradle.kts` now has a `release` signing config fed only by env vars (NEON_KEYSTORE_FILE/PASSWORD, NEON_KEY_ALIAS, NEON_KEY_PASSWORD); versionCode 100 / 4.0.0 (original game's last upload was code 26). CI job builds signed AAB+APK as a private draft release when the repo secrets `KEYSTORE_BASE64`, `KEYSTORE_PASSWORD`, `KEY_PASSWORD` exist (same names as the original repo). `.gitignore` blocks keystores/credentials.
- Track A: **host render harness** `tools/hostrender/run.sh` (real Game+Fx+Renderer on Mesa software GLES -> PNG frames of start/mid/boss/late scenes) plus side-by-side checks against the original JS game in headless Chromium. Findings fixed: ship/enemy sprites were ~0.55x of the original (player half-size 25->52, enemies r*1.75->r*3.0); bosses spawned at 1.1*max(W,H) instead of the original 0.55*max(W,H) (twice as far, long dead time).

- HUD داخل اللعبة: إعادة بناء على الأصل (ثلاث خانات HP / WAVE+XP / LEVEL بأشرطة رفيعة، صف أزرار توقف↔تشغيل وإعدادات بشفافية .72، حبّة عدّاد الأعداء). التوقف السريع بلا نافذة مثل الأصل.
- شاشة نهاية اللعبة: GameOverView (Canvas) على نمط الأصل: عنوان أحمر، بلاطات قتلى/موجات/مستوى/هذه الجولة، إجمالي الشظايا، حاول مجدداً/القائمة.
- شاشة رفع المستوى: بطاقات عمودية بعرض كامل مع شارة الندرة وسطر المستوى مثل الأصل.
- F7: شاشة القصة أعيد بناؤها على الأصل: بطاقات الفصول العشرون (أسماء/ألوان/تقدم) + عرض مستويات الفصل (جدول 5 أعمدة، 👑 زعيم، ⚔️ نخبة) + ملخص X/200 ونجوم.
- الإعدادات: مفاتيح التبديل داخل حافة البطاقة + أيقونة رأس القسم كالأصل.
- الإنجازات: أُعيد بناء الشاشة على الأصل (86 إنجازاً بترتيب الأصل، تبويبات الكل/جاهز/قيد التقدم/المستلم بالأعداد، ملخص X / 86، استلام الكل). إنجازات boss/weapon/special تبقى 0 حتى توفر النواة بياناتها.
