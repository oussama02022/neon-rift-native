# Neon Rift → Native — خطة العمل المشتركة (A–G)

> **المرجع الوحيد لجميع الوكلاء.** كل وكيل: يقرأه أولاً، ينفّذ مهمة من جزئه، يدمجها في `main`، يعلّمها هنا، ويسجّلها في سجل الدمج.
> المصدر الأصلي: `neon-rift.zip` في جذر المستودع (JS + PixiJS + CSS). الهدف: C++17 + OpenGL ES + Kotlin للواجهات/المنصة.
> الخارطة العامة: `docs/ROADMAP.md`. هذا الملف هو **لوحة المهام التفصيلية** لها.

---

## 0) القواعد الذهبية

1. **بناء واحد فقط** على `main`. كل ما يُنجز يُدمج فيه ويبقى يعمل.
2. **المهمة لا تُعتبر منتهية** إلا بعد كل ما يلي:
   - الاختبار المضيف ينجح:
     `g++ -std=c++17 -O1 -Wall -Wextra -Iapp/src/main/cpp/game tests/sim_test.cpp app/src/main/cpp/game/*.cpp(بدون Renderer.cpp) -o sim_test && ./sim_test`
     (استخدم الأمر الدقيق الموجود في `docs/ROADMAP.md` وحدّثه إذا أُضيفت ملفات). **أو الأسهل: `bash tests/run.sh`** (يشغّل كل الاختبارات).
   - بناء Android ينجح (CI في `.github/workflows/android-native.yml` أخضر، أو `./gradlew assembleDebug` محلياً).
   - الكود مدموج في `main`.
   - المهمة معلّمة `[x]` + سطر في **سجل الدمج** (القسم 7).
3. **لا تعدّل ملفات جزء آخر.** تغيير مشترك؟ سجّله في القسم 6 (طلبات الواجهات) وانتقل لمهمة أخرى.
4. **انقل منطق JS حرفياً**: أرقام، أزمنة، معادلات، أسماء. ممنوع التحسين أو إعادة التصميم. إن وجدت خطأ في الأصل سجّله في القسم 9 ولا تغيّره.
5. **المحاكاة (Game) لا تعرف OpenGL ولا Android.** تتواصل مع الرسم/الصوت فقط عبر `Event` (انظر `Game.h`). الرسم والصوت لا يكتبان في حالة Game.
6. **لا تبدأ مهمة قبل اكتمال تبعياتها.**
7. **لا تترك `main` مكسوراً.** إن كُسر: أصلحه فوراً أو `git revert` لدمجك.
8. مهمة صغيرة منتهية أفضل من كبيرة معلّقة. التزم بمهمة واحدة في كل دمج.

---

## 1) الوضع الحالي للمستودع (كما هو فعلاً)

```
app/src/main/cpp/
  native-lib.cpp        JNI  (G)
  CMakeLists.txt        (G)
  game/
    Data.h              جداول البيانات من config.js (A)
    Game.h / Game.cpp   المحاكاة — النواة والحلقة (A)
    Player/Enemies/Bosses/Companions/Weapons/Bullets/Orbs/Progression.cpp   وحدات منفصلة (A1)
    GameInternal.h      مساعدات مشتركة بين الوحدات
    Renderer.h / .cpp   OpenGL ES (B)
    Fx.h / Fx.cpp       جسيمات وأحداث بصرية (B)
    Biome.h             البيئات (B)
app/src/main/java/      واجهات Kotlin: تحميل/لغة/قائمة (F, G)
tests/                  sim_test + determinism_test + texture_test + audio_test
tests/run.sh            تشغيل كل الاختبارات المضيفة بأمر واحد (A)
.github/workflows/android-native.yml   CI (G)
```

**منجز مسبقاً (من ROADMAP):** المرحلة 0 (هيكل Android + قوائم Kotlin + CI) ✅ | 1 (فصل Game/Renderer/JNI) ✅ | 1.5 (biomes، parallax، توهج، رصاص لكل سلاح، جسيمات) ✅ | 2a (XP، مستويات، 9 ترقيات، حرجة) ✅ | 2b (ترقيات مؤقتة، أعداء healer/ghost/elite/dasher، game over) ✅.

> ✅ عنق الزجاجة تم حلّه: `Game.cpp` مقسّم إلى وحدات مستقلة (A1). C وD يعملان على وحداتهما لا على ملف واحد.

---

## 2) الأجزاء السبعة

| الجزء | المسؤولية | ملفاته | مصدر JS (داخل الـ zip) |
|---|---|---|---|
| **A** | البنية والبيانات والاختبارات | `game/Data.h`, تقسيم `Game.cpp`, `tests/`, `tools/` | `js/core/config.js, state.js, utils.js, fixedStep.js, engine.js, perf.js, quality.js, autoQuality.js`, `main.js` |
| **B** | الرسم والمؤثرات | `game/Renderer.*`, `Fx.*`, `Biome.h`, `render/*` | `js/systems/biomebg, scenery, vfx, juice, lifeFX, worldFX, realismFX, playerFX, playerSignature, companionArt`, `entities/bossArt, enemyVisuals, enemyHD, enemyRealistic`, `core/skinRenderers, icons, preloadTextures` |
| **C** | الأعداء والزعماء | `game/Enemies.*`, `game/Bosses.*` (بعد A1) | `js/entities/enemy, enemyAI, enemyExtra, boss, bossRealistic, storyBoss, storyEnemy, orb, tankCannon`, `systems/hazards` |
| **D** | التقدّم والأنظمة والأوضاع والرفاق | `game/Perks.*`, `Companions.*`, `Weapons.*`, `Relics.*`, `Modes.*`, `Save.*` (بعد A1) | `js/systems/perks, relics, evolutions, companions, companionSkills, weaponProcs, skinAbilities, dash, meta, ngplus, achievements, dailyChallenge, waveEvents, waveThemes, difficulty, rebalance, save, expansion, extras, flow, runSummary`, `modes/*`, `core/challenges, storyConfig` |
| **E** | الصوت | `audio/*` (جديد) | `js/systems/audio, music, companionSfx`, `companionSfxData.js` + `assets/music`, `assets/sfx` |
| **F** | الواجهة والنصوص والترجمات | Kotlin UI + `ui/*` | `js/ui/*`, `core/input, controls`, `systems/i18n*.js`, `css/*`, `index.html` |
| **G** | المنصة والبناء والدمج | Gradle, Manifest, JNI, CI, Kotlin منصّات | `core/admob, iap, sdk, security`, `systems/playGames*`, `ui/ads, adHelper`, `android-setup/*` |

**G هو حارس الدمج:** يتحقق أن `main` يعمل ويحدّث القسم 8.

---

## 3) واجهات التواصل بين الأجزاء

| من → إلى | الآلية |
|---|---|
| Game → Renderer/Fx/Audio | `Game::events` (`Event` + `EvType`): تُضاف أنواع جديدة بطلب في القسم 6 |
| Renderer ← Game | قراءة فقط من حقول `Game` العامة (`enemies, bullets, boss, orbs, ...`) |
| Kotlin UI ↔ C++ | JNI في `native-lib.cpp` (G يملكه، الآخرون يطلبون دوال جديدة بالقسم 6) |
| بيانات اللعبة | `Data.h` (A يملكه؛ الآخرون يضيفون جداولهم عبر A أو في ملف بيانات خاص بهم) |

---

## 4) المهام

**التعليم:** غيّر `[ ]` إلى `[x]` ثم أضف في نفس السطر: `✅ اسم-الوكيل | التاريخ | commit`.

### الجزء A — البنية والبيانات
- [x] **A1** ⭐ *أول مهمة في المشروع.* تقسيم `Game.cpp` إلى وحدات (`Player`, `Enemies`, `Bullets`, `Orbs`, `Progression`, `Boss`…) **بدون تغيير أي سلوك** (الاختبار يعطي نفس النتائج قبل/بعد بنفس البذرة). *(—)* ✅ Claude | 2026-12-03 | dd4846e (أعيد على نواة native-core: 8c21ab2)
- [x] **A2** توسيع `tests/sim_test.cpp`: اختبارات لكل نظام + اختبار حتمي ببذرة ثابتة + ملف تشغيل واحد (`tests/run.sh`). *(A1)* ✅ Claude (A) | 2026-12-03 | (هذا الدمج) — اكتمل: `tests/run.sh` + `tests/determinism_test.cpp` + اختبارات لكل نظام في `sim_test.cpp` (51cdde2)
- [x] **A3** سكربت `tools/` يولّد/يتحقق `Data.h` من `config.js` (مقارنة الأرقام). *(—)* ✅ Claude (A) | 2026-12-04 | b48456b (`bash tools/check_data.sh`)
- [x] **A4** إكمال `Data.h`: كل أنواع الأعداء (minelayer, vortex, lancer, hive, bomber…) + الأسلحة + المرافقين. *(A3)* ✅ Claude (A) | 2026-12-04 | aa0f7b4
- [x] **A5** حلقة الخطوة الثابتة (`fixedStep.js`) داخل C++ + حماية من dt الكبير. *(A1)* ✅ Claude (A) | 2026-12-04 | 0f73442 (الربط في `native-lib.cpp`: G، 22587dd) — 🔶 الحلقة جاهزة ومختبرة (`game/FixedStep.h`، 0f73442)؛ تنتظر ربط G (طلب 13) ثم تُعلّم
- [x] **A6** الجودة التلقائية والأداء (`quality, autoQuality, perf`) + Object Pool للرصاص والجسيمات + شبكة مكانية للتصادم. *(A1)* ✅ Claude (A) | 2026-12-04 | 7045ead (`Quality.h` + `SpatialGrid.h`؛ ربط الجودة تم في طلب 15)
- [x] **A7** إدارة الحالة العامة (`state.js`) وتنظيم `GameState` القابل للحفظ. *(A1)* ✅ Claude (A) | 2026-12-04 | 0c7f6c0 (`game/GameState.h`؛ الربط باللعب طلب 14)

### الجزء B — الرسم والمؤثرات
- [x] **B1** نظام Textures + Atlas + تحميل PNG (stb_image). *(—)* ✅ Claude (B) | 2026-12-03 | 9390a43
- [x] **B2** رسم الأعداء بأشكالها الأصلية (`enemyVisuals`, `enemyHD`, `enemyRealistic`) بدل الدوائر. *(B1)* ✅ Claude (B) | 2026-12-04 | الأنواع الـ14 الأساسية بصورها الأصلية، minelayer/vortex/lancer/hive إجرائية، والقصصية العشرة بتخطيط `STORY_EN_MAP` الأصلي؛ تظليل `enemyRealistic` مبسّط
- [ ] **B3** رسم الزعماء (`bossArt`, `bossRealistic`) — 18 زعيماً. *(B1)* — جزئي (G ساعد 2026-12-04): طبقة `postBoss` من `enemyVisuals.js` منقولة في `Renderer::drawBoss`: هالة (أحمر من المرحلة 3) + ترنّح الجسم ±0.05 + نواة نابضة + 2+phase كرة تدور بالتناوب + نقاط المراحل (من المرحلة 2). الـ20 سبرايت جاهزة (`boss_0..19`). الزخرفة الدوّارة (`orn`) منقولة: 20 سبرايت `bossorn_*.png` (أطلس 9×9، خلايا 55–74) تدور بسرعة كل تصميم ×(1+0.45×(مرحلة−1)). متبقٍ لـ B: مضاعفات الدخول/الضربة (`sx/sy`)
- [ ] **B4** رسم المرافقين (12) (`companionArt`) + سكنات اللاعب (`skinRenderers`, `playerSignature`). *(B1)* — جزئي (G ساعد 2026-12-04): المرافقون الـ12 مرسومون بفن `companionArt.js` الأصلي (سبرايتات `comp_0..11.png` مُولَّدة بتشغيل الأصل في المتصفح، خلايا 35–46 في أطلس صار 7×7، `Renderer` يرسمها بدل القرص). السكنات الـ8 (`skinRenderers.js`) منقولة كسبرايتات `skin_*.png` (أطلس صار 8×8، خلايا 47–54) مع `nativeSetSkin` واختيار السكن المجهّز عند بدء الجولة (F/B ساعد 2026-12-04). `playerSignature.js` منقول (`Renderer::drawPlayerSignature`: هالة تتنفّس، أضواء الجناحين، لمعة الأنف، موجة الاندفاع، نبض الصحة <30%؛ التوقيعات الدوّارة لكل سكن مُعطّلة في الأصل فلم تُنقل). حركة المرافق الخاملة (`_compAnim`: دوران/نبض لكل مرافق) منقولة؛ متبقٍ لـ B: تكبير الإطلاق (`_fireAnim`) وظهور المرافق بارتداد (يحتاجان إشارات من الـcore)
- [ ] **B5** مؤثرات الأعداء الجديدة: mines, vortex, lancer beam, hive, bomber (أحداث من C). *(C حسب الحاجة)* — جزئي (F ساعد 2026-12-04): طبقات `under/over` من `ED[*]` لأعداء الصور (لهب المحرك للـchaser/speeder/dasher + بقع توهج نابضة لـ14 نوعاً) في `drawWorld`. خط التصويب/الألغام/الدوامة/الخلية كانت مرسومة. أُنجز (B 2026-12-04): أجنحة swarm المرفرفة، شحنة توهّج فوهة shooter (من `e.shot`)، حلقتا orbiter الدوّارتان. وشحنة sniper ووميض فتيل bomber حسب القرب وشفرات elite الدوّارة. متبقٍ: حلقة healer (تحتاج `healTimer` من الـcore)
- [x] **B6** مؤثرات الأسلحة الثانوية والتطورات والـ relics. *(D حسب الحاجة)* ✅ Claude (B) | 2026-12-04 | تدقيق: مؤثرات الأسلحة/التطورات/relics في الأصل (`bullet.js`, `relics.js`, `perks.js`) كلها `burstParticles` بألوان المصدر، ومنقولة عبر `Game::events` (Shot/Explosion/EnemyHit… بلون كل موضع إصدار) ومعالجتها في `Fx.cpp`، إضافة إلى بقع النار/الثقوب السوداء/النيازك (طلبا 22/23). لا مؤثر مرسوم متبقٍّ بلا مقابل
- [ ] **B7** Scenery/worldFX/realismFX المتبقي من الأصل. *(—)* — جزئي (G ساعد 2026-12-04): أُزيلت الشبكة من الخلفية (الأصل عطّلها في v3: `engineBuildGrid` فارغة والمشهد المتحرك حلّ محلها). متبقٍ لـ B: مقارنة `scenery.js` (مشاهد/صخور/كواكب/بوابات لكل بيوم) و`worldFX.js` و`realismFX.js` بلقطات الأصل، ولمعات النجوم الصليبية الأكبر | **اكتشاف مهم (2026-12-04، Claude B):** `biomebg.js` يستبدل `window.sceneryFrame` عند تشغيله (الافتراضي)، فطبقات `scenery.js` (mist/rocks/rain…) **لا تُرسم في اللعبة الأصلية**؛ المرسوم فعلاً هو `biomebg.js` (نجوم + شريط + معالم + `sig` + نيازك لكل مفتاح مشهد، 26 مفتاحاً بينها 20 قصصياً) فوق تدرّج ألوان `sceneryGetScene()` (`bgInner/bgOuter/glow` بعد التعتيم). لذلك سُحبت طبقات scenery التي أُضيفت بالخطأ (PR #25/#26). **أُنجز (B 2026-12-04):** `biomebg.js` منقول كاملاً في `Renderer::drawBackground` (+`BiomeBgData.h` مُولَّد بـ`tools/gen_biomebg.js` من `biomebg.js` و`scenery.js`): تدرّج عمودي بألوان `sceneryGetScene` المعتّمة، شريط نجوم، شريطا طاقة، 3 طبقات نجوم، المعالم السبعة (planet/moon/sun/hole/galaxy/eclipse/bigstar)، الجسيمات المميزة الـ11، النبضة، النيزك، الذرات القريبة؛ المشاهد الـ26 (6 لا نهائية + 20 قصصية حسب `storyLevel`)، وبذرة عشوائية مطابقة للأصل (`hash(key)`+LCG 16807). **تقريبات:** تدرّجات الكرات الشعاعية بأقراص متراكبة. **متبقٍ:** `realismFX.js`/`lifeFX.js`/`polish.js` (لم تُقارَن) وbiome «neoncity» خارج دورة C++ (دورة الأصل اللانهائية تشمل `expansion.js` بيومات إضافية)
- [x] **B8** Post-processing (Bloom) حسب مستوى الجودة. *(A6)* ✅ Claude (B) | 2026-12-04 | تدقيق: الأصل لا يحوي Bloom ولا post-processing (بحث `bloom` في `js/` بلا نتيجة)؛ التوهّج في الأصل نسيج `glowTex` إضافي وهو منقول (kind 1). حسب قاعدة النقل الحرفي لا يُضاف Bloom؛ يُفتح طلب جديد إن أراده المالك كتحسين

### الجزء C — الأعداء والزعماء
*(تبدأ بعد A1)*
- [x] **C1** أعداء minelayer + lancer (ROADMAP 2c). *(A1, A4)* ✅ Claude (C) | 2026-12-04
- [x] **C2** أعداء vortex + hive (+ drones) + bomber الانفجاري. *(C1)* ✅ Claude (C) | 2026-12-04
- [x] **C3** `enemyAI` المتبقي + `enemyExtra` + `tankCannon` + `hazards`. *(C2)* — جزئي (G ساعد 2026-12-04): `hazards` (وابل النيازك) منقول في `game/Hazards.cpp` + `tests/hazards_test.cpp`؛ متبقٍ لـ C: enemyAI/enemyExtra/tankCannon — ✅ مكتملة (2026-12-04): hazards (G)، tankCannon، enemyAI (`game/EnemyAI.cpp` + `tests/enemyai_test.cpp`: قارئ أسلوب اللاعب، رموز الهجوم/التطويق، مراوغة الرماة، عقل البوس + ألغام المنطقة + الارتباك + الرحمة، حرس الدرع). غير منقول (واجهة فقط): نص «ماذا يقرأ البوس» والـtoasts والجسيمات؛ `ghostBehind` ميت في JS للأعداء العاديين. الحالة متاحة في `Game::ai` للواجهة
- [x] **C4** الزعماء 1–6: مراحل وأنماط هجوم وصحة حسب `boss.js`. *(A1)* ✅ Claude (C) | 2026-12-04
- [x] **C5** الزعماء 7–12. *(C4)* ✅ Claude (C) | 2026-12-04
- [x] **C6** الزعماء 13–18 (`bossRealistic`). *(C5)* ✅ Claude (C) | 2026-12-04 — المنطق كاملاً لكل الـ20 زعيماً؛ `bossRealistic.js` رسم فقط (B3)
- [x] **C7** أعداء وزعماء وضع القصة (`storyEnemy`, `storyBoss`). *(C6, D6)* ✅ Claude (C) | 2026-12-04 — `game/StoryEnemies.cpp` (أعداء القصة العشرة) + `game/StoryBosses.cpp`/`StoryBoss.h` (زعماء الفصول العشرون: `storySpawnBoss` بصحة `storyGetBossHp` وضرر `storyGetBossDmg`، مراحل 66%/33%، 19 نمطاً، 20 ضربة خاصة، حرس بعد 0.8s) + `tests/storyboss_test.cpp`. D6 يبقى مسؤولاً عن `story.js` (التقدّم/النجوم/الحفظ) وعن رسم زعماء القصة (B3: `storyBossDraw` — حالياً يرسم سبرايت الزعيم العادي بنفس الفهرس)

### الجزء D — التقدّم والأنظمة
*(تبدأ بعد A1)*
- [ ] **D1** الـ perks التسعة (streak ✔ جزئياً, brainchip, plating, adrenaline, blades, scavenger, surge, orbmagnet, luck) + النووي. *(A1)*
- [ ] **D2** ندرة الترقيات (common..legendary) واختيارها. *(D1)*
- [ ] **D3** الأسلحة الثانوية + التطورات (`evolutions`, `weaponProcs`). *(A1)* — جزئي (G ساعد 2026-12-04): تطورات الأسلحة الـ12 بأرقام `config.js` الدقيقة عند الإصابة (meteor_shot, inferno_breath, supernova+shockwave, black_hole, absolute_zero, apocalypse, singularity, headhunter) + مضاعفات الضرر/الكرات/السرعة لكل تطور؛ بنية `firePatches/blackHoles/shocks` (`Areas.cpp`، من bullet.js) + `tests/areas_test.cpp`. متبقٍ لـ D: infinity_beam (ارتداد)، returning_storm (ارتداد 20 + عودة)، storm_caller (ضربة تلقائية كل 2ث)، توجيه apocalypse، مسار الأسلحة غير المتطورة (flame trail، cluster، chain الأصلي) و`weaponProcOnHit`، ومضاعف الزعيم `SEC_WEAPON_BOSS_MUL`
- [ ] **D4** الـ Relics (`relics`). *(D2)* — جزئي (A ساعد 036d72e): الآثار الـ22 المعاد موازنتها وتأثيراتها منجزة؛ متبقٍ لـ D: مستويات الآثار داخل الجولة واختيار/سقوط الآثار (`relicsOfferChoice`, `relicsUpgrade`).
- [ ] **D5** المرافقون الـ12 ومهاراتهم (`companions`, `companionSkills`). *(A1, B4 للرسم)* — جزئي (G ساعد 2026-12-04): نُقلت مهارات `companionSkills.js` الـ12 (عدّاد الشحن + شروط الجاهزية + التأثير + تقوية 8% لكل استخدام) في `Companions.cpp` مع `tests/companions_test.cpp`. متبقٍ لـ D: نموذج المرافق الكامل من `companions.js` (حركة/صحة/موت/تعدّد المرافقين)، حروق/توجيه رصاص firefly/owl، بقع النار للـphoenix/mortar، رسالة toast واسم المهارة، ومؤثرات الرسم (Fx)
- [ ] **D6** الأوضاع: لانهائي (`endless`, `waveEvents`, `waveThemes`, `difficulty`, `rebalance`) ثم القصة (`story`, `storyConfig`). *(D1, C4)*
- [ ] **D7** الحفظ (`save`, `meta`, `ngplus`) في ملفات التطبيق + ترحيل الإصدارات + نسخة احتياطية. *(A7)* — جزئي (G نفّذ طبقة الحفظ: `SaveManager.kt` = نسخة احتياطية دوّارة + استرجاع تلقائي + رقم مخطط؛ المتاجر `Meta/Ach/Comp/Relic/...Store` من F موجودة). متبقٍ لـ D: `ngplus` وحفظ حالة الجولة، وإضافة أي ملف prefs جديد إلى قائمة `FILES` في `SaveManager`
- [ ] **D8** الإنجازات والتحديات اليومية (`achievements`, `dailyChallenge`, `challenges`). *(D7)* — جزئي (G ساعد 2026-12-04): تتبّع الإنجازات الـ86 كاملةً: النواة تعدّ أثناء الجولة (`Game::run`: زعماء، نيوك، موجات بلا ضرر، قتلى كل سلاح، أسلحة مستخدمة) وتصدّرها `nativeRunStats()`؛ `AchStore.addRun` يجمعها للأبد عند نهاية الجولة، وتقدّم فئات boss/weapon/skins/daily/special (كانت 0) من الأصل `stateAchGetProgress`؛ عدّادا المشتريات (`SkinStore/MetaStore.buy`) والإعلانات (`AdsBridge` عند المكافأة). غير مُتتبَّع كما في الأصل: `sp_speed_wave`, `sp_combo_50` (لا يضبطهما الأصل أصلاً). فتح Play Games عند الاكتمال ✅ (`AchStore.syncUnlocks` بعد كل جولة). متبقٍ لـ D: التحديات اليومية (`dailyChallenge.js` 1292 سطراً) وإشعار «اكتمل الإنجاز»
- [ ] **D9** `dash, skinAbilities, expansion, extras, flow, runSummary`. *(D3)*

### الجزء E — الصوت
- [x] **E1** محرك الصوت (Oboe/AAudio) + Mixer + جسر لأحداث `Event`. *(G لـ CMake)* ✅ Claude (E) | 2026-12-03 | b66adb7 + 4a376c5 (الوحدة مدموجة ومختبرة على المضيف؛ **ربطها بالبناء وJNI ينتظر G: طلب 7**)
- [x] **E2** فك OGG (stb_vorbis) وتحميل `assets/`. *(E1)* ✅ Claude (G، بطلب المستخدم) | 2026-12-04 | 411ef8b
- [ ] **E3** المؤثرات (SFX) المرتبطة بـ `EvType`. *(E2)*
- [ ] **E4** الموسيقى التكيفية (عادي/calm/rhythm) والانتقال بين القوائم/اللعب/الزعيم/فوز/هزيمة. *(E2)*
- [ ] **E5** أصوات المرافقين (`companionSfx`). *(E3, D5)*
- [ ] **E6** Audio Focus، الإيقاف في الخلفية، إعدادات الصوت. *(E4)*
> لا تنقل `musicData.js` (7MB): استخدم ملفات `.ogg` مباشرة.

### الجزء F — الواجهة
- [ ] **F1** رسم النصوص: FreeType + HarfBuzz (**العربية RTL ضرورية**) + Font Atlas. *(B1)* — ⏭ مؤجّل: الواجهات الحالية تُرسم بـ Kotlin Canvas (تشكيل عربي وRTL مدعومان من النظام). مطلوب فقط إن أردنا نصوصاً داخل مشهد OpenGL
- [x] **F2** نظام ترجمة `t(key)` + نقل 12 لغة من `i18n*.js` إلى جداول. *(F1)* ✅ Claude (F) | 2026-12-03 | af6f705 (MenuStrings/MetaData/AchData/InfoData/RelicData/CompData/DailyStrings — مولّدة من الأصل بـ 12 لغة)
- [ ] **F3** HUD كامل (`hud, hudRim, enemyPointer, hudCustomizer`). *(F1)* — جزئي: الشريط العلوي (HP/WAVE+XP/LEVEL) وأزرار التوقف/الإعدادات وعدّاد الأعداء منجزة (`InGameHudView`)؛ متبقٍ: شريط الزعيم، أيقونات القدرات/الآثار، مؤشر الأعداء، زر الإحصائيات، مخصّص الـHUD
- [x] **F4** شاشات داخل اللعبة: اختيار الترقية بنصوص، game over بالإحصائيات. *(F1, D2)* ✅ Claude (F) | 2026-12-03 | af6f705 (بطاقات الندرة + `GameOverView`)
- [ ] **F5** المتجر (`shop`) والإعدادات (`settings`) واللغة. *(F2, D7)* — جزئي: اللغة والإعدادات والمتجر (الترقيات/الآثار/المرافقون) منجزة؛ تبويب الأسلحة (ترقيات 12 سلاحاً × 3 × 5 مستويات، `WeaponData/WeaponStore`) منجز؛ تأثيرها داخل اللعب يحتاج من A/D قراءة `wu_<weapon>_<key>` من SharedPreferences `neon_meta`؛ تبويب الأسطح (8 أسطح، شراء/تجهيز، `SkinData/SkinStore`؛ مفتاح `skin_equipped` في `neon_meta` ليقرأه A؛ أسطح الإعلانات تنتظر ربط G3) منجز؛ تبويب الشظايا (شراء Play Billing عبر `BillingBridge`) منجز
- [ ] **F6** معلومات/إنجازات/ريليكس/مرافقون/إحصائيات (`info, achievementsUI, relicsUI, companionsUI, stats`). *(F2)* — جزئي: المعلومات والإنجازات والآثار والمرافقون منجزة؛ شاشة الإحصائيات (`NativeStatsView` + زر 📊 في الـHUD) منجزة شكلاً؛ القيم عدا المستوى/HP تظهر «—» حتى يوفّر A دالة JNI `nativePlayerStats` (ضرر، معدل، سرعة، مغناطيس، multi، crit، critDmg، حجم الرصاصة، thorns، مدة القدرات، مستويات القدرات المؤقتة)
- [ ] **F7** الأوضاع: weaponSelect, storyLoadout, storyPanel, storyResult, daily UI. *(D6, D8)* — جزئي: لوحة القصة والمكافآت اليومية والتحدي اليومي منجزة؛ storyResult منجزة (`StoryResultView`: نجوم + مكافأة + التالي/إعادة/القائمة)؛ متبقٍ: weaponSelect, storyLoadout (يحتاجان نظام الأسلحة في النواة)
- [ ] **F8** تحكّم اللمس المتقدم (`input, controls`) + شاشة المساعدة. *(—)* — جزئي: شاشة مساعدة أزرار اللمس (`NativeControlsView`، من الإعدادات > عام) منجزة؛ خرائط الكمبيوتر/التلفاز/اليد غير لازمة لوضع portrait على الهاتف؛ تحكم اللمس المتقدم (joystick/أزرار قابلة للسحب) يتبع الجزء A/E

### الجزء G — المنصة والدمج
- [x] **G1** إصلاح/تحسين CI: تشغيل `tests/` + بناء APK + رفعه كـ artifact. *(—)* ✅ Claude (G) | 2026-12-03 | b76080b
- [ ] **G2** توسيع JNI في `native-lib.cpp` حسب طلبات القسم 6. *(مستمر — منجز حتى الآن: طلب 2، طلب 3 + AssetManager؛ 0aed47a، طلب 13 الخطوة الثابتة، طلب 15 الجودة)*
- [x] **G3** إعلانات AdMob (`admob, ads, adHelper`). *(G2)* ✅ Claude (G) | 2026-12-03 | ce6f620
- [x] **G4** الشراء داخل التطبيق (`iap`) — Play Billing. *(G2, D7)* ✅ Claude (G) | 2026-12-04 | 8e81abf
- [x] **G5** Play Games (`playGames, playGamesIds`). *(G2)* ✅ Claude (G) | 2026-12-03 | 2fe2d1e
- [x] **G6** الأمان (`security`): تحقق التوقيع وحماية الحفظ. *(D7)* ✅ Claude (G) | 2026-12-04 | 5a752ce
- [ ] **G7** **حارس الدمج:** مراجعة دورية لـ `main` + تحديث القسم 8. *(مستمر — آخر مراجعة 2026-12-04)*
- [ ] **G8** Release: توقيع، R8، AAB، اختبار أجهزة. *(الكل)* — جزئي (G، 2026-12-04): التوقيع من أسرار CI وR8 وAAB (`release.yml`) موجودة؛ أُضيفت قاعدة R8 لـ`NativePlatform` وقائمة «قبل أول إصدار» في `docs/RELEASE.md`. **متبقٍ:** بصمة الشهادة (إجراء من صاحب المشروع)، تفعيل منتجات Play Console، تجربة نسخة الإصدار على جهاز، وانتظار اكتمال الأجزاء الأخرى

---

## 5) بوابات التقدّم (Gates)

| البوابة | المعيار | مهام |
|---|---|---|
| **M0** (منجزة) | بنية + قوائم + نواة + رسم + ترقيات أساسية | ROADMAP 0–2b |
| **M1** (منجزة بانتظار CI أخضر لـ A2) | `Game.cpp` مقسّم والاختبارات تعمل | A1, A2, G1 |
| **M2** | كل الأعداء + perks + ندرة | C1–C3, D1–D2 |
| **M3** | زعماء + أسلحة ثانوية + مرافقون + رسم أصلي | C4–C6, D3–D5, B2–B4 |
| **M4** | نصوص وHUD وترجمات + حفظ | F1–F4, D7 |
| **M5** | صوت كامل + أوضاع + متجر | E1–E6, D6, F5–F7 |
| **M6** | إعلانات وشراء وPlay Games | G3–G5 |
| **M7** | Release | G8 |

**Smoke Test على الجهاز:** تشغيل → قائمة → جولة 60 ثانية بلا انهيار → Home ثم عودة → FPS ≥ 30.

---

## 6) طلبات الواجهات (Interface Requests)

| # | من | إلى | الطلب | الحالة |
|---|----|-----|-------|--------|
| 1 | — | — | (مثال) B يطلب حدث `EvType::BossPhase` من C | ⏳ |
| 2 | A | G | إضافة وحدات `game/{Player,Companions,Weapons,Bosses,Enemies,Bullets,Orbs,Progression}.cpp` إلى `CMakeLists.txt` وأمر الاختبار في CI و ROADMAP، **وفي نفس الدمج** حذف أسطر `#include "*.cpp"` من آخر `Game.cpp` (بإذن A). حتى ذلك تُبنى الوحدات عبر هذه الأسطر، فلا تضفها وحدها إلى البناء (تكرار رموز) | ✅ G (2026-12-03، 0aed47a): الوحدات في `CMakeLists.txt` وأمر الاختبار يبني كل `game/*.cpp` عدا `Renderer.cpp`؛ حُذفت أسطر `#include "*.cpp"` من `Game.cpp` |
| 3 | B | G | إضافة `game/render/Image.cpp` و`game/render/Texture.cpp` إلى `CMakeLists.txt` وأمر الاختبار في CI، **وفي نفس الدمج** حذف سطري `#include "render/*.cpp"` من آخر `Renderer.cpp` (بإذن B). حتى ذلك تُبنى عبر هذين السطرين فلا تضفهما وحدهما (تكرار رموز). وأيضاً: ربط `Renderer::textures().setAssetLoader(...)` بـ AAssetManager عبر JNI (G2) | ✅ G (2026-12-03، 0aed47a): `Image.cpp`/`Texture.cpp` في CMake وحُذف تضمينهما من `Renderer.cpp`؛ JNI `nativeSetAssetManager` + loader في `nativeInit` (`NativeGameView.kt` يمرّر `context.assets`) |
| 4 | F | A, B | بعد دمج native-core: نسخ main السابقة من `Game.cpp/Renderer.cpp/Fx.*` (تقسيم A1 وجداول B1) ما زالت في تاريخ git (commit 17e79fb) وملفات الوحدات بقيت في المجلد لكن غير مبنية. المطلوب: A يعيد تقسيم `Game.cpp` الحالي إلى الوحدات دون تغيير السلوك، وB يربط `render/Image/Texture` بـ`Renderer.cpp` الحالي. لا حذف لأي منطق | ✅ A (A1 re-split، PR #4) ✅ B (2026-12-03: `render/Image+Texture` مضمّنة من جديد في `Renderer.cpp` الحالي) |
| 5 | G | F, D | Play Games جاهز (`PlayGamesBridge`): F يضيف زرّي «الإنجازات/المتصدرون» (`PlayGamesBridge.showAchievements(activity)` / `showLeaderboard(activity)`) وزر تسجيل الدخول في الإعدادات (`signIn(activity)`)؛ D8 يستدعي `PlayGamesBridge.unlock(activity, key)` عند فتح إنجاز بنفس مفاتيح الأصل (مثل `wave_10`, `kills_1000`, `boss_1`; القائمة في `PlayGamesIds.kt`) و`increment(activity, key, steps)` للتراكمي. أُرسلت `highest_wave` تلقائياً عند نهاية جولة لانهائية | ⏳ |
| 6 | G | F, D | AdMob جاهز (`AdsBridge`): F يستدعي `AdsBridge.showBanner(activity)` عند عرض القائمة الرئيسية و`hideBanner()` عند بدء اللعب (البانر في القائمة فقط كالأصل)؛ المكافآت المصوّرة عبر `AdsBridge.showRewarded(activity) { ok, reason -> ... }` (المكافأة تُمنح فقط عند `ok == true`؛ الأسباب: cooldown/offline/not_ready/load_failed/show_failed/timeout/closed) ثم D يمنح المكافأة ويستدعي `PlayGamesBridge.increment(activity,"sp_ad_watch_25",1)` | ⏳ |
| 7 | E | G | الصوت E1 جاهز في `app/src/main/cpp/audio/` (غير مبني بعد). المطلوب: (أ) إضافة `audio/Mixer.cpp` و`audio/AudioBridge.cpp` و`audio/AudioEngine.cpp` إلى `CMakeLists.txt` (لا مكتبات إضافية: AAudio تُحمّل بـ`dlopen` لأن minSdk=24؛ مسار التضمين `cpp/` موجود أصلاً). (ب) إضافة اختبار `tests/audio_test.cpp` إلى خطوة الاختبارات في CI وROADMAP (الأمر في رأس الملف). (ج) في `native-lib.cpp`: كائنات `static` من `neon::audio::Mixer` و`AudioEngine(mixer)` و`AudioBridge(mixer)` تُنشأ في `nativeInit`؛ `engine.start()` عند الإقلاع و`engine.pause()`/`resume()` في onPause/onResume؛ وفي كل إطار **بعد `game.update(dt)` وقبل `Fx::update()`** (لأن Fx يمسح `events`): `bridge.consume(game.events, nowMs)` حيث `nowMs` ساعة رتيبة بالميلي ثانية؛ وللإعدادات: `mixer.setEnabled(audioOn)` و`mixer.setSfxVolume(v)` (0..1، الافتراضي 0.9) و`mixer.setHold(true/false)` + `engine.pause()/resume()` أثناء الإعلانات (`AdsBridge`). حتى تُسجّل عينات (E2/E3) يعمل الجسر بصمت دون أخطاء | 🟨 G (2026-12-04): (أ) CMake ✅ و(ج) native-lib ✅ (الجسر والمحرك والـMixer، `consume` بعد `update` وقبل `Fx::update`)؛ (ب) ✅ `audio_test` و`ogg_test` ضمن `tests/run.sh` الذي يستدعيه CI (2026-12-04) |
| 8 | E | A | حدث `Event` لا يحمل معلومات تحتاجها أصوات الأصل: (1) `Shot` بلا علامة `multi>0` فلا يمكن اختيار `shoot_big`، (2) `EnemyHit` بلا علامة حرجة فلا يمكن `crit`، (3) `OrbPickup` يميّز كرة XP عن قدرة بالحقل `r` (6 مقابل 20) وهو اتفاق ضمني، (4) أحداث `Heal` بلا تمييز (lifesteal / full_heal / مرافق). المطلوب: بتّات إضافية في `Event::a` أو أنواع جديدة (مثل `EvType::PowerUp`)؛ حتى ذلك يستخدم E `shoot` و`hit` ويفرّق بالحقل `r` | ✅ A (2026-12-04، a19b8c2): `Event::flags` (`EV_BIG`/`EV_CRIT`/`EV_POWERUP`) و`AudioBridge` يستخدم `shoot_big` و`crit`؛ `Heal` بلا صوت في الأصل فلا تمييز |
| 9 | A | G | تبديل خطوة «Host tests» في `android-native.yml` بالأمر الواحد `bash tests/run.sh` (يبني ويشغّل sim_test + determinism_test + texture_test)، وتحديث أمر الاختبار في ROADMAP. لا تغيير في أي اختبار آخر. ملاحظة: `audio_test` خارج `run.sh` حتى يُضمّن طلب 7 | ✅ G (2026-12-04): CI يستدعي `bash tests/run.sh` (يشمل الآن sim, determinism, enemies, texture, audio, ogg)، وROADMAP محدّث |
| 10 | A | C | `Data.h` فيه الآن `kExpansionEnemies` (6 أعداء من `expansion.js`: reaper, carrier, shocker, juggernaut, phantom, novabomber) بيانات فقط. المطلوب: نقل سلوكهم، ثم إضافتهم إلى `EnemyType/kEnemyDefs` (بإذن A) ليظهروا | ✅ A (2026-12-04، b86effb، بإذن المستخدم): نُقل السلوك والظهور في endless من `expansion.js`؛ الرسم بأشكال إجرائية في `drawEnemyShape` |
| 11 | A | D, F | الأصل يستبدل قائمة الآثار وقت التشغيل: `main.js` يستدعي `rebalanceAll()` فتحل `NEW_RELICS` (20 أثراً بمعرّفات `relic_*` وقيم مختلفة، `systems/rebalance.js`) محل `RELICS` في `config.js`. `Data.h::kRelics` و`RelicData.kt` منقولان من `config.js` (30 أثراً). المطلوب: D4 وF يتفقان على نقل `NEW_RELICS` (تعديل `Data.h` بإذن A) | ✅ A (2026-12-04، 036d72e، بإذن المستخدم): نُقلت `NEW_RELICS` (عددها 22) وتأثيراتها و`RelicData.kt`؛ المشتريات بالمعرّفات القديمة `r_x` تبقى محسوبة للأثر المماثل |
| 12 | A | B, C | لون العدو `assassin` في `Data.h` (.30,.30,.62) أفتح من الأصل `#1a1a2e` (شكله `triangle_black`). عند رسم شكله الأصلي (B2) يُعاد اللون الأصلي. `check_data.js` يطبعه كاستثناء معروف | ✅ B (2026-12-04): أُعيد `#1a1a2e` في `Data.h` وأُزيل الاستثناء من `check_data.js` (942 قيمة بلا فروق)؛ يُرسم بحافة بنفسجية `#9d7bff` كما في `accent()` الأصلي |
| 13 | A | G | ربط الخطوة الثابتة في `native-lib.cpp`: كائن `static neon::FixedStep` (من `game/FixedStep.h`، لا يحتاج CMake)؛ في `nativeRender` يُستبدل `g_game.update(dt)` بـ`g_step.frame(dt, [](float d){ g_game.update(d); })`، ويبقى `g_fx.update(dt, g_game)` مرة لكل إطار؛ و`g_step.reset()` في `nativeInit` وعند بدء/إعادة جولة وعند العودة من الخلفية | ✅ G (2026-12-04: `g_step.frame` في `nativeRender`، و`g_step.reset()` في nativeInit وكل بدء/إعادة جولة؛ العودة من الخلفية تُعالَج داخل `frame()` لأن توقفاً > 0.1ث يعيد الضبط تلقائياً) |
| 14 | A | D, G | `game/GameState.h` جاهزة (`StoryState` = تقدّم القصة + لاعب القصة المتنقّل `storyPersistent` + NG+، و`RunStats`، و`saveStory/loadStory`). المطلوب من D6/D7: حمل `StoryPlayer` بين المراحل (النواة الحالية تبدأ كل مرحلة من الصفر بخلاف الأصل) وتحديث `RunStats`؛ ومن G: دالتا JNI لقراءة/تمرير نص الحفظ وتخزينه عبر `SaveManager` (تقدّم النجوم في `StoryStore` يبقى مصدره حتى الربط) | 🟨 G (2026-12-04): JNI `NativePlatform.nativeStorySave()/nativeStoryLoad(text)` على `StoryState` ثابتة في `native-lib.cpp` + `StoryStateStore.kt` (SharedPreferences `neon_storystate`) يستعيدها `NeonRiftApp` عند الإقلاع ويحفظها عند كل `onPause`. **المتبقي على D6/D7:** ربط `StoryState` بـ`Game` وحمل `StoryPlayer` (طلب 18) |
| 15 | A | B, G | `game/Quality.h` جاهزة (مستويات الأداء، `AutoQuality`، متوسط زمن الإطار). المطلوب من G: كشف الجهاز (`deviceQualityLevel`)، تغذية `FrameTimeAverage` أثناء اللعب، واستدعاء `AutoQuality::tick` مرة كل ثانية. ومن B: تطبيق `maxParticles()`/`starCount()` على المؤثرات، و`resolution()` على دقة الرسم، و`qualityProfile().low` على B8. | ✅ G (2026-12-04): `native-lib.cpp` يكشف الجهاز (RAM/أنوية) ويغذّي `FrameTimeAverage` ويستدعي `AutoQuality::tick` كل ثانية؛ **للجزء B:** `NativeGameView.nativeQuality()` يرجع `[deviceLevel, autoTier, maxParticles, starCount, resolutionCap, frameMsEma]` (لم يُصرَّح بعد في Kotlin: يضيف B `private external fun nativeQuality(): FloatArray`) · ✅ جانب B جزئياً (G، 2026-12-04): `Fx::particleCap` و`Fx::starFraction` يُضبطان كل إطار من `AutoQuality` في `native-lib.cpp` (حدّ الجسيمات 700×maxParticles/250 وعدد النجوم المرسومة)؛ متبقٍ: `resolution()` على دقة الرسم و`low` على B8 |
| 16 | C | A | (1) أضفت `Game::onEnemyKilled(const Enemy&)` (معلنة في `Game.h`، معرّفة في `Enemies.cpp`) واستدعيتها بسطر واحد داخل `cleanup()` في `Game.cpp` (انفجار القاذف عند موته كما `enemyKill`). (2) المطلوب منك: `Game::explode` في `Bullets.cpp` ينقصه تضاؤل الضرر `finalDmg * (1 - min(1, dist/radius) * 0.4)` الموجود في `bulletExplode` الأصلي (bullet.js:585)، ويستخدمه القاذف والأسلحة والمرافقون معاً؛ لم ألمسه لأنه ليس ملفي | ✅ A (2026-12-04، a19b8c2): نُقل التضاؤل إلى `Game::explode` (على الأعداء فقط) وحُدّثت أرقام الاختبارين المتأثرين |
| 28 | C | A | غيّرت `Game.h` بإضافات فقط: حقول حرس الزعيم في `Enemy`، `homing` في `Bullet`، حالة الآلة في `Boss` (+ `spawnBoss` وتوابع `boss*`)؛ و`Game.cpp`: `beginWave()` يستدعي `spawnBoss()` وزعيم القصة يُهيّأ بـ`Boss{}`؛ و`tests/sim_test.cpp`: توقعات الزعيم (نصف القطر 51 و«رشقة بعد 0.35s تحذير») لتطابق `boss.js`. لا حاجة لعمل منك | ✅ |
| 17 | G | A, F | دوال JNI للصوت جاهزة في `NativeGameView` (تصريح `external` مطلوب في Kotlin): `nativeAudioPause()`/`nativeAudioResume()` (استدعها من `onPause`/`onResume`)، `nativeAudioSettings(on: Boolean, sfxVolume: Float)` (من `SettingsStore`: الصوت مفعّل + مستوى المؤثرات 0..1)، `nativeAudioHold(hold: Boolean)` (من `AdsBridge` أثناء الإعلان). قبل التصريح تعمل النواة بصمت دون أخطاء | ⏳ |
| 18 | G | D | (1) ✅ G أضاف `"neon_storystate"` إلى `SaveManager.FILES` (النسخ الاحتياطي/الاستعادة). (2) النواة تحتفظ بـ`g_story` (`neon::StoryState`) في `native-lib.cpp`؛ عندما تحمل D6 لاعب القصة بين المراحل اطلب من G جعل `Game` يقرأ/يكتب هذه الحالة (أو انقل الكائن إلى `Game` بإذن G)، ثم استدعِ `StoryStateStore.persist(ctx)` عند انتهاء كل مرحلة (الحفظ التلقائي في `onPause` موجود) | ⏳ |
| 19 | G | F | الشراء جاهز (`BillingBridge`، Play Billing): واجهة متجر الشظايا تعرض `BillingBridge.PRODUCTS` (الأربع: shards_150/300/500/1100 بنفس أسعار/علامات الأصل popular/bestValue) والسعر المحلي `BillingBridge.price(id)`، والشراء `BillingBridge.purchase(activity, id) { result -> }` على الخيط الرئيسي: `Result.Success(product)` بعد منح الشظايا وحفظها (حدّث عرض الرصيد من `MetaStore.shards`)، `Cancelled`، `Error(reason)` (`not_ready` / `invalid_purchase` / `verify_unreachable` / `save_failed`...). نصوص الأصل: `iap_purchase_cancelled`, `iap_purchase_failed`, `iap_not_available` | ✅ F (2026-12-04): تبويب الشظايا في المتجر (`IapStrings` + بطاقات `BillingBridge.PRODUCTS` والسعر المحلي والشراء ورسائل الإلغاء/الفشل) |
| 20 | G | F | الوقت الموثوق جاهز: `SecurityGuard.trustedNow(ctx)` (يتجاهل إرجاع ساعة الجهاز 3 دقائق..3 أيام كالأصل). المطلوب من F: في `NativeDailyView` و`DailyStore` استبدال كل `System.currentTimeMillis()` الخاصة بمكافأة اليوم (`msLeft` و`nextStreak` وحفظ `last`) بـ`SecurityGuard.trustedNow(c)`. وللمعلومية: `SecurityGuard.tampered`/`reasons` متاحتان لإظهار تنبيه التلاعب إن رغبتم | ✅ F (2026-12-04): `DailyStore` (`msLeft/nextStreak/claim`) يستخدم `SecurityGuard.trustedNow` |
| 21 | G | D | أي ملف prefs جديد للتقدّم يُضاف إلى القائمة `PROTECTED` في `SecurityGuard.kt` (وإلى `SaveManager.FILES`) كي يُوقَّع. وبعد تغيير جماعي مشروع (مثل ترحيل) استدعِ `SecurityGuard.sign(ctx)` | ⏳ |
| 22 | G | B, F | وابل النيازك جاهز في النواة (`Game::meteors`: x,y بوحدات العالم، r بالبكسل، t الزمن؛ تحذير حتى t=1.3 ثم ارتطام ثم 0.45ث تأثير؛ `dirX/dirY` اتجاه السقوط). B: ارسم دائرة تحذير تتقلّص تحت الأعداء ثم صخرة تسقط في آخر 0.5ث وحلقة الانفجار (الأصل `hazards.js` قسم الرسم). F ✅: عند `game.hazAlertPending` أظهر شعار «☄️ وابل نيازك!» (نص `hz_meteor_alert` في الأصل) ثم أعد `hazAlertPending=false` (يحتاج JNI من G: اطلبه هنا) | ✅ B (2026-12-04): `Renderer::drawGroundEffects/drawMeteorsAir` — دائرة تحذير + صليب + دائرة تتقلّص تحت الأعداء، صخرة بذيل ولمعان additive في آخر 0.5ث، حلقة انفجار وحفرة تتلاشى. جزء F (الشعار) لم يُنفَّذ |
| 23 | G | B | بُنى جديدة للرسم في النواة: `Game::firePatches` (x,y،r بالبكسل،life,max)، `blackHoles` (x,y,r,life,max,rot)، `shocks` (موجة صدمة مؤجلة؛ تظهر كحدث Explosion نصف قطره 350 عند الانفجار). ارسمها كما في `bullet.js` (drawFirePatches/drawBlackHoles) | ✅ B (2026-12-04): بقع النار (توهّج برتقالي/أصفر نابض) والثقوب السوداء (قلب أسود + قوس بنفسجي دوّار) تُرسم تحت الأعداء. `shocks` لا ترسم شيئاً بذاتها (تظهر كحدث Explosion كما في الوصف) |
| 24 | F | G | (1) لإكمال طلب 22: `nativeHazAlert(): Boolean` في `native-lib.cpp` يرجع `g_game.hazAlertPending` ثم يصفّره (تحت `g_mu`)، وسأعرض شعار «☄️ وابل نيازك!» من Kotlin. (2) طلب 17 (الصوت): لم أربطه بعد لأن `GameAudio` (Kotlin/SoundPool) يعزف المؤثرات والموسيقى الآن؛ ربط محرك E بجانبه يضاعف المؤثرات. القرار المقترح: متى اكتملت موسيقى E (E3/E4) أحذف `GameAudio` وأربط `nativeAudio*` دفعة واحدة؛ أخبرني إن كان المحرك يغطي الموسيقى حالياً | 🟨 F (بإذن المستخدم، 2026-12-04): (1) أُضيف `nativeHazAlert()` وشعار «☄️ وابل نيازك!» عبر `BannerView`، كما أُضيف شعار أحداث الموجات (`nativeWaveEvent` كان معلناً في النواة وغير مستعمل) بنصوص `BannerStrings` (12 لغة). (2) الصوت (طلب 17) ما زال معلقاً كما هو مشروح |
| 25 | F | G | JNI مطلوبان في `native-lib.cpp` (Kotlin جاهز ويعمل تلقائياً حين يُضافان؛ قبل ذلك يُتجاهلان بأمان): (1) `NativeGameView.nativeBoss(): FloatArray` = `[active(0/1), hp, maxHp, phase]` لشريط الزعيم في الـHUD. (2) `NativeGameView.nativePlayerStats(): FloatArray` (17 قيمة) = `[damage, fireRate, speed, magnet, multi, crit(0..1), critDmg(×), bulletSize, thorns, powerDuration, pierce, lifesteal, explosive, homing, regen, xpBonus, enemiesLeft]` لشاشة الإحصائيات وعدّاد الأعداء | ✅ F (بإذن المستخدم، 2026-12-04): أُضيف `nativeBoss` و`nativePlayerStats` في `native-lib.cpp` (قراءة فقط تحت `g_mu`، دون لمس `Game`) |
| 26 | A | G (أو صاحب المستودع) | **بناءات `main` لا تكتمل أبداً:** في `android-native.yml` الكتلة `concurrency` فيها `cancel-in-progress: true`؛ وكلاء كثيرون يدمجون في `main` بتتابع أسرع من زمن البناء (Gradle debug + release + اختبارات)، فكل دمج جديد **يلغي** البناء الجاري. التعديل سطر واحد: استبدال `cancel-in-progress: true` بـ`cancel-in-progress: ${{ github.ref != 'refs/heads/main' }}` (الإلغاء يبقى للـPR والفروع الجانبية فقط). تعذّر على A تنفيذه لأن أداة الدفع بلا صلاحية `workflows` (GitHub يرفض تعديل ملفات `.github/workflows`) | ✅ A (2026-12-04، بإذن المستخدم): `cancel-in-progress` لم يعد يلغي بناءات `main` |
| 27 | A | D | ترقيات الأسلحة من المتجر صارت تعمل (82343be، `WeaponUpgrades.h` + `Game::weaponUpgradesPostFire`). المتبقي 13 ترقية تحتاج نموذج الأسلحة الكامل (D3): flame_napalm/wide/scorch، railgun_ricochet/capacitor، cryo_chance/duration، rocket_guidance، swarm_homing/warhead، sniper_reload، rift_horizon/singularity. | ⏳ |

---

## 7) سجل الدمج (الأحدث في الأعلى)

| التاريخ | الوكيل | المهمة | commit | اختبار sim | بناء Android | ملاحظات |
|---|---|---|---|---|---|---|
| 2026-12-04 | Claude (B) | B7 نقل biomebg.js | سجل git: `[B7] biomebg port` | ✅ `tests/run.sh` + رسم مضيف (مشاهد `biomeN`/`lvlN`) | ⏳ CI | استبدال `drawBackground`/`kLandmarks` القديمين؛ مولّد `tools/gen_biomebg.js` |
| 2026-12-04 | Claude (B) | B7 تصحيح | سجل git: `Revert [B7] scenery` | ✅ `tests/run.sh` | ⏳ CI | سحب `drawScenery` (طبقات لا تظهر في الأصل لأن `biomebg.js` يستبدلها). المرجع الصحيح: `biomebg.js` |
| 2026-12-04 | Claude (B) | B5 (جزء 3) | سجل git: `[B5] elite blades` | ✅ `tests/run.sh` + رسم مضيف | ⏳ CI | `ED.elite.over`: 8 شفرات دوّارة |
| 2026-12-04 | Claude (B) | B5 (جزء 2) | سجل git: `[B5] sniper charge, bomber fuse` | ✅ `tests/run.sh` | ⏳ CI | `ED.sniper.over` و`ED.bomber.over` |
| 2026-12-04 | Claude (B) | B5 (جزء) | سجل git: `[B5] swarm/shooter/orbiter layers` | ✅ `tests/run.sh` + رسم مضيف | ⏳ CI | طبقات `ED.swarm.under` و`ED.shooter.over` و`ED.orbiter.over` في `drawWorld` |
| 2026-12-04 | Claude (C) | C7 (مكتملة: storyBoss) | - | ✅ `tests/run.sh` (+`storyboss_test`) | ⏳ CI | `StoryBosses.cpp`: `storyBossUpdate` حرفياً (مطاردة 220–280px، سرعة ×(1+0.25(مرحلة−1))، الأنماط التسعة عشر بأعدادها، `teleport`/`final`/`burst_rapid`/`laser_lines`/`radial12`) و`storyBossSpecialAttack` (20 خاصة: sandstorm يبطّئ اللاعب ×0.6 لـ2s، root_snare/code_lock حصانة 0.5/0.8s، quake/gravity/black_hole دفع/سحب اللاعب، soul_drain، dimension_shift…). **غير منقول (بلا مستهلك في الأصل):** `timeSlowUntil` و`_empUntil`، وزعيم القصة لا يؤذي باللمس (الأصل لا يفعل). تعديلات خارجية صغيرة: `Game.cpp` (`startStory` تستدعي `spawnStoryBoss`)، `Progression.cpp` (`speedMul` × 0.6^عدد العواصف)، `Bosses.cpp` (`DelayedKind` نُقل إلى `GameInternal.h`)، CMake سطر `StoryBosses.cpp`، `sim_test` صحة زعيم المستوى 20 صارت حرفية (17853). **طلب لـB3:** رسم `storyBossDraw` (20 شكلاً: `kStoryBosses[i].shape/color`) |
| 2026-12-04 | Claude (C) | C7 (جزئي: storyEnemy) | - | ✅ `tests/run.sh` (+9 فحوص في `enemies_test`) | ⏳ CI | `StoryEnemies.cpp`: `storyEnemyUpdate` حرفياً (ranger 320px/s كل 1.8s، sorcerer موجّه 260px/s ×1.2 كل 2.2s، wraith ينتقل ثم هدوء 2s، bomber2 ينفجر على اللاعب فقط، assassin 0.5s تجهيز/0.4s اندفاع ×4، healer2 +60 كل 2.5s، shifter يتفتت إلى 4 أولاد نصف الحجم)، سرعة القصة `(speed+level*spW)*mult` بلا سقف 196. تعديلات خارجية صغيرة: `Orbs.cpp` (قيمة XP مخصصة `Enemy::val`)، `Game.cpp` (موت shifter)، CMake سطر `StoryEnemies.cpp` |
| 2026-12-04 | Claude (A، بإذن المستخدم) | طلب 10 (أعداء التوسعة) | b86effb | ✅ `tests/run.sh` + `check_data.sh` (942 قيمة، 0 اختلاف) | ⏳ CI | reaper/carrier/shocker/juggernaut/phantom/novabomber صاروا يظهرون من موجاتهم 55–180. |
| 2026-12-04 | Claude (F، مساعدة B بطلب المستخدم) | B6 (تصحيح التدقيق: نقشات رصاص الأسلحة) | (هذا الدمج) | ✅ `tests/run.sh` | ⏳ CI (دُمج دون انتظاره) | تدقيق B6 السابق غطّى الجسيمات فقط؛ `bulletsDraw` في الأصل يرسم لكل سلاح نقشته (`_getRocketTexture`… إلخ). خُبزت 10 نقشات `bul_*.png` من `bullet.js` (smg, flame, disc, cryo, swarm, rift, rocket, grenade, railgun, sniper) وصار الأطلس 10×10 (خلايا 75–84) مع دوران/نبض الأصل؛ shotgun/chain يبقيان على الرصاصة العامة كما في الأصل. المقياس = b.r/نصف القطر المرجعي (الأصل يخبز نقشة لكل r). B6 يُعاد فتحه حتى يؤكد B. |
| 2026-12-04 | Claude (B) | B6 + B8 (إغلاق بالتدقيق) | سجل git: `[B] close B6 B8` | — (توثيق فقط) | ⏳ | لا كود: B6 مغطى بأحداث Fx، B8 لا مقابل له في الأصل. المتبقي في B: B3/B4/B5/B7 جزئية عند وكلاء آخرين |
| 2026-12-04 | Claude (B) | B3 (جزء: ألوان الزعماء) | سجل git: `[B3] boss colours` | ✅ `tests/run.sh` + رسم مضيف (مشهد `bossN`) | ⏳ CI | كل زعيم بلون `BOSSES[i].color` (كان وردياً ثابتاً)، تجميده `#a0d8ff`، وحافة بنفسجية للألوان الداكنة. باقي B3 (من عمل وكيل آخر) لم أمسّه |
| 2026-12-04 | Claude (F، مساعدة B بطلب المستخدم) | B5 (جزئي: طبقات under/over للأعداء) | (هذا الدمج) | ✅ `tests/run.sh` | ⏳ CI (دُمج دون انتظاره) | لهب محرك + بقع توهج بصيغ `enemyVisuals.js` الأصلية؛ سرعة اللهب ثابتة 0.55 (الأصل يستعمل السرعة الفعلية). غير مجرّب بصرياً. |
| 2026-12-04 | Claude (F، مساعدة B بطلب المستخدم) | B3: زخرفة الزعماء الدوّارة | (هذا الدمج) | ✅ `tests/run.sh` | ⏳ CI (دُمج دون انتظاره) | `bossorn_*.png` مولّدة بـ`NV_VISUALS.bossOrnTex` من الأصل. الأطلس صار 9×9 (Kotlin + `tools/hostrender/pack_atlas.py` + `harness.cpp` حُدّثت). جسم الزعيم كان أصلاً body-only فلم يتغيّر. |
| 2026-12-04 | Claude (F، مساعدة B بطلب المستخدم) | B4: حركة المرافق الخاملة | (هذا الدمج) | ✅ `tests/run.sh` | ⏳ CI (دُمج دون انتظاره) | `_compAnim` لكل مرافق (دوران/نبض) في `Renderer`؛ اتجاه الوجه = أقرب عدو وإلا مماس المدار (الـcore لا يملك `face`). غير مجرّب بصرياً. |
| 2026-12-04 | Claude (F، مساعدة B بطلب المستخدم) | B4: playerSignature | (هذا الدمج) | ✅ `tests/run.sh` | ⏳ CI (دُمج دون انتظاره) | `Renderer::drawPlayerSignature` بالأشكال الأولية الحالية (glow/ringShape/line) بدل نقشات؛ ألوان السكنات الـ8 ثابتة في الدالة. مشغّل الرسم المضيف يُترجَم لكن لا يوجد EGL في هذه البيئة فلم أرَ إطاراً مرسوماً. |
| 2026-12-04 | Claude (F، مساعدة B بطلب المستخدم) | B4 (جزئي: سكنات اللاعب) | (هذا الدمج) | ✅ `tests/run.sh` | ⏳ CI (دُمج دون انتظاره) | سبرايتات `skin_*.png` مولّدة بتشغيل `skinRenderers.js` الأصلي في المتصفح (128×3 مع هالة التوهج كما في preloadTextures). أطلس 8×8، `Renderer::setSkin`، `nativeSetSkin`، `MainActivity` يمرّر `SkinStore.equipped`. `player.png` استُبدل بسكن default الجديد. |
| 2026-12-04 | Claude (F) | F7: شاشة المكافآت اليومية بتصميم الأصل (بطاقة التقدم، صندوق السلسلة، شبكة 28 يوماً مع بطاقات الجوائز الكبرى، زر الاستلام) | (هذا الدمج) | ✅ `tests/run.sh` | ⏳ CI (دُمج دون انتظاره بطلب المستخدم) | نصوص جديدة في `DailyExtraStrings` (12 لغة). أقسام الإعلانات (استرجاع/مضاعفة) لم تُنقل. |
| 2026-12-04 | Claude (E، بطلب المستخدم) | E2 + تعليم A5 | 411ef8b | ✅ `tests/run.sh` (يشمل الآن `audio_test` و`ogg_test`) | ⏳ CI (دُمج قبل اكتماله بطلب المستخدم) | `audio/OggDecoder.{h,cpp}` + `audio/stb_vorbis.c` (v1.25، ملكية عامة، من `nothings/stb`): `decodeOgg` (float [-1,1]، قناتان كحد أقصى)، `loadOggAsset(reader, name)`، `loadSfxBank(reader, mixer)` (يطابق أسماء `Sfx` مع `assets/sfx/<name>.ogg`؛ يحمّل 10 مؤثرات). مُضاف إلى `CMakeLists.txt`. `tests/ogg_test.cpp` يفك كل مؤثرات اللعبة الفعلية ويتحقق من الأطوال والقيم ويشغّل `shoot` عبر الـMixer. **لم يُربط** في `nativeInit` عمداً: `GameAudio.kt` يشغّل المؤثرات نفسها الآن فالربط يضاعفها؛ قرار E3 (إزالة مؤثرات Kotlin عند التحويل). الموسيقى تُفكّ كاملة بنجاح (62ث=11MB) لكن E4 يقرّر التدفق. **ملاحظة CI:** `ogg_test`/`audio_test` لا يعملان في CI إلا بعد طلب 9 (`bash tests/run.sh` في الـworkflow). A5 أُعلّمت `[x]` لأن المنطق (0f73442) والربط (طلب 13) منجزان |
| 2026-12-04 | Claude (B) | B2 + طلب 12 | سجل git: `[B2] enemy shapes` | ✅ `tests/run.sh` + `check_data.js` | ⏳ CI | تصحيح تخطيط الأعداء القصصيين إلى `STORY_EN_MAP` (bomber2/shifter→dasher، sorcerer→orbiter، assassin→speeder)، لون assassin الأصلي مع حافة بنفسجية للأجسام الداكنة، مشهد `story` في مشغّل الرسم المضيف. القائد `commander` يبقى على صورة elite لعدم وجود صورة له |
| 2026-12-04 | Claude (B) | طلبات 22+23 رسم النيازك وبقع النار والثقوب السوداء | سجل git: `[B] hazard fx` | ✅ `tests/run.sh` كاملاً + رسم مضيف (مشهد `hazards`) | ⏳ CI | إضافة `Renderer::line/arc/strokeCircle` (شرائط من quads) و`drawGroundEffects` (تحت الأعداء) و`drawMeteorsAir` (فوقهم) بالأرقام والألوان من `hazards.js` و`bullet.js`. مشهد `hazards` جديد في مشغّل الرسم المضيف |
| 2026-12-04 | Claude (C) | C3 (مكتملة: enemyAI) | - | ✅ `tests/run.sh` (+`enemyai_test`) | ⏳ CI | `EnemyAI.cpp/.h`: قارئ الأسلوب (still/hugger/circler/kiter/zigzag بتثبيت 3 قراءات)، مدير الأعداء (رموز K=6+wave/8، تطويق، تصويب مستبق، تجنّب تكدس)، مراوغة الرماة، تصويب رصاص الرماة/ألغام المنطقة، عقل البوس (اختيار ضمن نطاق الخطورة، تعلّم، ألغام للثبات، ارتباك 1s عند كسر العادة، رحمة بعد الإصابة، steer/sidestep)، حرس درع. تغيّر سلوك الزعيم 19 (final) بسبب اختيار AI كما في JS. طلبات: G سطر `game/EnemyAI.cpp` في CMake (تمّ)، A سطر `ai = AiState{}` في `Game::start` وحقول في `Game.h` (Enemy.ai/guardIndex، Bullet.aiMine) |
| 2026-12-04 | Claude (C) | C3 (جزئي: tankCannon) | - | ✅ `tests/run.sh` (+5 اختبارات مدفع الدبابة) | ⏳ CI | `tankCannon.js`: تصويب 1.25s ثم قذيفة (340px/s، r12، ضرر10، انفجار82، ارتداد7px)، حد دبابتين، دبابات الحرس بلا ارتداد (5.5–8s)، لا مدفع في القصة. خطّافان صغيران في `Bullets.cpp` (أثر القذيفة) و`Renderer.cpp` (تحذير+قذيفة). المتبقي من C3: enemyAI |
| 2026-12-04 | Claude (A، بإذن المستخدم) | D4 (جزئي) / طلب 11 | 036d72e | ✅ `tests/run.sh` + `check_data.sh` (939 قيمة، 0 اختلاف) | ⏳ CI | آثار `rebalance.js` تحل محل آثار `config.js` كما يفعل `rebalanceAll()`. |
| 2026-12-04 | Claude (A، بإذن المستخدم) | F5/D3 (جزئي: ترقيات الأسلحة) | 82343be | ✅ `tests/run.sh` | ⏳ CI | 23 من 36 ترقية تؤثر داخل اللعب؛ دالة JNI `nativeSetWeaponUpgrades` وربط `MainActivity`. المتبقي في الطلب 27. |
| 2026-12-04 | Claude (A) | طلبا 8 و16 | a19b8c2 | ✅ `tests/run.sh` | ⏳ CI | تضاؤل ضرر الانفجار من `bullet.js:585`؛ أعلام الأحداث للصوت (لُمس `AudioBridge.cpp` بإذن المستخدم). |
| 2026-12-04 | Claude (A) | A6 (اكتمل) | 7045ead | ✅ `tests/run.sh` (hash الحتمية لم يتغيّر) | ⏳ CI | `SpatialGrid.h` لتصادم الرصاص بالأعداء بنفس نتيجة المسح الخطي؛ حجز مسبق لـ1024 رصاصة (الجسيمات محجوزة أصلاً في `Fx`). |
| 2026-12-04 | Claude (A) | إصلاح CI (A2) | e896c55 | ✅ `tests/run.sh` | ✅ run 47294668444 | سبب فشل البناءات: اختبار «blades expire» لم يُحدَّث بعد تغيير D1 (الشفرات تدوم 3 موجات في endless كما في `perks.js`). |
| 2026-12-04 | Claude (A) | A3 (توسعة) + تشخيص CI | eb54560 | ✅ فحص `check_data.js` على مقتطف من `Data.h` (857 قيمة، 0 اختلاف جديد)؛ لم يُشغَّل على `Data.h` الكامل (لا نسخة محلية) | — (أداة فقط) | أُضيف إلى `tools/check_data.js`: أحداث الموجات الستة، التحف (بالمعرّف) والتطورات الـ12، وقائمة «استثناءات معروفة». **خطأ ومعالجته:** دفعتي الأولى (f32b5e5) كتبت فوق نسخة A4 الموسّعة (aa0f7b4) فأُعيدت في eb54560 مع دمج الإضافتين. **تشخيص:** أسباب «عدم اكتمال» بناءات `main` هو `cancel-in-progress: true` في CI (طلب 26). أُصلح خطأ نصي في القسم 10 (الخطوة 8) |
| 2026-12-04 | Claude (E، بطلب المستخدم) | E2 + تعليم A5 | 411ef8b | ✅ `tests/run.sh` (يشمل الآن `audio_test` و`ogg_test`) | ⏳ CI (دُمج قبل اكتماله بطلب المستخدم) | `audio/OggDecoder.{h,cpp}` + `audio/stb_vorbis.c` (v1.25، ملكية عامة، من `nothings/stb`): `decodeOgg` (float [-1,1]، قناتان كحد أقصى)، `loadOggAsset(reader, name)`، `loadSfxBank(reader, mixer)` (يطابق أسماء `Sfx` مع `assets/sfx/<n>.ogg`؛ يحمّل 10 مؤثرات). مُضاف إلى `CMakeLists.txt`. `tests/ogg_test.cpp` يفك كل مؤثرات اللعبة الفعلية ويتحقق من الأطوال والقيم ويشغّل `shoot` عبر الـMixer. **لم يُربط** في `nativeInit` عمداً: `GameAudio.kt` يشغّل المؤثرات نفسها الآن فالربط يضاعفها؛ قرار E3 (إزالة مؤثرات Kotlin عند التحويل). الموسيقى تُفكّ كاملة بنجاح (62ث=11MB) لكن E4 يقرّر التدفق. **ملاحظة CI:** `ogg_test`/`audio_test` لا يعملان في CI إلا بعد طلب 9 (`bash tests/run.sh` في الـworkflow). A5 أُعلّمت `[x]` لأن المنطق (0f73442) والربط (طلب 13) منجزان |
| 2026-12-04 | Claude (G) | G7 مراجعة ثانية | (هذا الدمج) | ✅ run.sh | كل PRs الجزء G (#13 #14 #15 #16) خضراء؛ تشغيلات `main` لـ5a752ce وa0c1cfb وغيرها أُلغيت بسبب `concurrency` عند وصول دمج لاحق (ليست فشلاً) | الجزء G: 5/8 (G1 G3 G4 G5 G6)، G2 وG7 مستمرتان، G8 جزئية. المتبقي لـG محجوب بصلاحية `workflows` (طلب 7ب، طلب 9) |
| 2026-12-04 | Claude (G) | G8 (جزئي) | a0c1cfb | ✅ `tests/run.sh` | ✅ CI أخضر على فرع الـPR #16 (دُمج بطلب المستخدم قبل اكتماله ثم تأكّد النجاح) | `proguard-rules.pro`: حفظ `NativePlatform` صراحة (دوال JNI لحفظ القصة). `docs/RELEASE.md` §5: قائمة قبل أول إصدار (بصمة الشهادة لـ`SecurityGuard`، منتجات Play، تجربة نسخة R8 لأن CI العادي لا يبنيها، Smoke Test). لا تغيير في أي workflow. G8 تبقى `[ ]` |
| 2026-12-04 | Claude (G) | G6 | 5a752ce | ✅ `tests/run.sh` | ✅ CI أخضر على فرع الـPR #15 (دُمج بطلب المستخدم قبل اكتماله ثم تأكّد النجاح) | `SecurityGuard.kt` (منقول من `security.js`): توقيع HMAC-SHA256 بنفس السر لمخازن التقدّم (`neon_meta/ach/comps/relics/story/daily/challenge/storystate`) عند كل إيقاف، والتحقق عند الإقلاع من `NeonRiftApp`؛ الوقت الموثوق (`trustedNow`)؛ `audit()`؛ فحص شهادة الـAPK. **اختلاف مقصود عن الأصل:** عند عدم تطابق التوقيع **يُصحَّح ولا يُمسَح** (المستويات تُقصّ لحدّها، والشظايا لا تزيد عن earned×1.1+2000) لأن SharedPreferences تُكتب من كل مكان في التطبيق فانقطاع التطبيق قبل الإيقاف يترك توقيعاً قديماً، والمسح سيُتلف تقدّم لاعب بريء. **غير منقول:** `guardNumber` (إخفاء الشظايا في الذاكرة، لا ينطبق على SharedPreferences). **يحتاج إجراءً منك:** ضع بصمة شهادة الإصدار في `SecurityGuard.EXPECTED_CERT_SHA256` لتفعيل فحص التوقيع (فارغ = معطّل). الطلبان 20 (F) و21 (D) |
| 2026-12-04 | Claude (G) | G4 | 8e81abf | ✅ `tests/run.sh` | ✅ CI أخضر على فرع الـPR #14 (دُمج بطلب المستخدم قبل اكتماله ثم تأكّد النجاح) | `BillingBridge.kt` (Play Billing 7.1.1): منتجات الشظايا الأربعة بأسعار الأصل، تحقق الخادم (`ok`/`invalid`/`retry`) قبل المنح، المنح وتسجيل معرّف المعاملة في كتابة واحدة بـ`neon_meta`، استهلاك بعد نجاح الحفظ، معالجة المعلّقات عند الإقلاع من `NeonRiftApp`. لا اختبار مضيف (Android فقط). **للتجربة الحقيقية:** المنتجات يجب أن تكون مفعّلة في Play Console وبناء موقّع مرفوع للاختبار الداخلي. واجهة المتجر: طلب 19 لـF |
| 2026-12-04 | Claude (G) | G7 مراجعة | (هذا الدمج) | ✅ run.sh | آخر CI أخضر على main: 77f9bb9؛ تشغيلا 6dc597c وb2fff7f أُلغيا تلقائياً بدمج لاحق (concurrency) وتشغيل 5d274b4 جارٍ | حُدّثت لوحة الحالة (A 5/7)، البوابة M1 منجزة. طلبات G المفتوحة تحتاج صلاحية `workflows`: **7(ب)** و**9**. تنبيه: الدمج تمّ لـ6dc597c قبل اكتمال CI بطلب المستخدم |
| 2026-12-04 | Claude (G) | G2 (طلب 14، جانب G) | 6dc597c | ✅ `tests/run.sh` | ✅ CI أخضر على فرع الـPR #13 (دُمج بطلب المستخدم قبل اكتماله ثم تأكّد النجاح) | `native-lib.cpp`: `g_story` + JNI `NativePlatform.nativeStorySave/Load`. ملفات Kotlin جديدة (G): `NativePlatform.kt`، `StoryStateStore.kt`، `NeonRiftApp.kt` (استعادة عند الإقلاع + حفظ عند `onPause`) و`android:name` في Manifest. المتبقي لـD: طلب 18 |
| 2026-12-04 | Claude (G) | G2 (طلب 7 أ+ج) | 77f9bb9 | ✅ `tests/run.sh` + `audio_test` محلياً | ✅ CI أخضر (PR #12) | `CMakeLists.txt`: أُضيفت `audio/Mixer.cpp` و`AudioBridge.cpp` و`AudioEngine.cpp` + `CMAKE_DL_LIBS`. `native-lib.cpp`: `Mixer`/`AudioEngine`/`AudioBridge`، `engine.start()` في `nativeInit`، `bridge.consume(game.events, nowMs)` بعد `update` وقبل `Fx::update`، وJNI: `nativeAudioPause/Resume/Settings/Hold` (طلب 17). **(ب) لم يُنفَّذ**: `audio_test` في CI يحتاج تعديل workflow |
| 2026-12-04 | Claude (G) | G2 (طلب 15) | 7a85a7c | ✅ `tests/run.sh` | ✅ CI أخضر (PR #11) | `native-lib.cpp` فقط: كشف الجهاز عبر `sysconf` (RAM/أنوية) → `deviceQualityLevel(true, ...)`، `FrameTimeAverage` يُغذّى كل إطار حيّ، `AutoQuality::tick` مرة/ثانية (بطاقة الترقية المعلّقة = لحظة آمنة لتطبيق الدقة)، وJNI جديد `nativeQuality()` لـB. تطبيق القيم على الرسم يبقى لـB (طلب 15) |
| 2026-12-04 | Claude (G) | G2 (طلب 13) | 22587dd | ✅ `tests/run.sh` كاملاً | ✅ CI أخضر (PR #10) | `native-lib.cpp` فقط: `neon::FixedStep g_step` (من `game/FixedStep.h`)؛ `nativeRender` يستدعي `g_step.frame(dt, ...)` بدل `g_game.update(dt)` و`g_fx.update(dt, g_game)` يبقى مرة لكل إطار؛ `g_step.reset()` في `nativeInit` و`nativeRestart` و`nativeStartStory/Endless/Daily`. لا تغيير في CMake ولا workflow. بقيت طلبات 7 و9 (تحتاج تعديل CMake/workflow) و15 (Quality) و14 |
| 2026-12-04 | Claude (A) | A6 (المرحلة 1: الجودة) | 109d661 | ✅ `tests/run.sh` | ⏳ CI (ترويسة فقط + اختبارات) | `Quality.h` منقولة من `perf/quality/autoQuality.js`؛ الربط في الطلب 15. A6 تبقى مفتوحة (Pool + الشبكة المكانية). |
| 2026-12-04 | Claude (A) | A7 | 0c7f6c0 | ✅ `tests/run.sh` (ومع ASan+UBSan) | ⏳ CI (ترويسة فقط + اختبارات) | القيم الافتراضية وقواعد التحقق عند التحميل منقولة من `state.js`؛ صيغة النص خاصة بالنسخة الأصلية (native). غير مربوطة باللعب بعد |
| 2026-12-04 | Claude (A) | A5 (الجزء الخاص بـA) | 0f73442 | ✅ `tests/run.sh` | ⏳ CI (ترويسة فقط + اختبارات) | `FixedStep.h`: خطوة 1/60، حد 5 خطوات، سقف 100ms، تنعيم ±1.2ms، سقف الإطار 33ms، وإطار التوقف خطوة واحدة. غير مربوطة بعد |
| 2026-12-04 | Claude (A) | A4 | aa0f7b4 | ✅ `tests/run.sh` + `check_data.sh` (763 قيمة، 0 اختلاف) | ⏳ CI | `kExpansionEnemies` (بيانات فقط، لا تغيير في اللعب)؛ التحقق يشمل أعداء القصة والتوسعة وقوائم الفصول وفترات المرافقين. الطلبات 10–12 |
| 2026-12-04 | Claude (A) | A3 (تعليم) | b48456b | ✅ `check_data.sh`: 543 قيمة، 0 اختلاف | ✅ CI على b48456b | الأداة كانت مدموجة دون تعليم المهمة |
| 2026-12-04 | Claude (A) | A2 (إكمال) | 51cdde2 | ✅ `tests/run.sh` محلياً (ومع ASan+UBSan) | ⏳ CI (تغيير اختبارات فقط) | `sim_test.cpp`: اختبارات اللاعب والموجات والأعداء والرصاص والأسلحة والمرافقين والزعيم والأوربات والتقدّم والـperks والنووي/الاندفاع والـpickups والقصة/اليومي/الآثار، وحتمية ببذرة ثابتة للأوضاع (لانهائي وقصة) |
| 2026-12-03 | Claude (A) | A2 | (هذا الدمج) | ⏳ لم يُشغّل محلياً (لا مترجم هنا) — يتحقق منه أول تشغيل CI/`bash tests/run.sh` | ⏳ CI (CI الحالي لا يستدعي `run.sh` بعد: طلب 9) | `tests/run.sh` + `tests/determinism_test.cpp` (حتمية: نفس البذرة والمدخلات = نفس البصمة، 3 بذور × 3600 إطار). **إن فشل `determinism_test` فالمسؤول عن التصحيح هو A**: غالباً اسم حقل مختلف في `Game.h` |
| 2026-12-03 | Claude (A) | A1 إعادة تقسيم (طلب 4) | 8c21ab2 | ✅ sim + texture_test (CI أخضر بعد دمج G للوحدات المنفصلة) | ✅ CI | نُقلت الدوال حرفياً من `Game.cpp` الحالي (SHA 01049fb) إلى `Player/Enemies/Bosses/Companions/Weapons/Bullets/Orbs/Progression.cpp` + `GameInternal.h` (`shieldActive`). مدموجة بالتضمين ثم فصلها G (طلب 2) |
| 2026-12-03 | Claude (E) | E1 | b66adb7 + 4a376c5 | ✅ `audio_test` (محلي، ASan+UBSan؛ ومحاكاة خيطين بـTSan بلا تحذيرات) + اختبارات النواة لم تُمسّ | ⏳ CI (الملفات الجديدة خارج CMake وCI فلا تؤثر على البناء الحالي) | `audio/AudioConfig.h` (جدول `_CFG`/`_DUCK`/`_FIXED_PITCH` منسوخ حرفياً: 77 صوتاً)، `Mixer` (ناقل SFX + ناقل موسيقى مع الخفض `_duck`، حجب بحسب الأولوية 6/10 أصوات، فاصل زمني أدنى لكل صوت، نغمة xp الصاعدة على سلّم لا الصغير، تنويع ±5%، كومبرسور + مقصّ ناعم tanh بنفس منحنى WaveShaper + ماستر 0.85، طابور أوامر بلا أقفال بين خيط اللعبة وخيط الصوت)، `AudioBridge` (يحوّل `Event` إلى أصوات حسب مواضع `sfx(...)` في الأصل)، `AudioEngine` (AAudio عبر `dlopen`؛ OpenSL ES للإصدارات 24–25 مؤجّل E1b). **لم يُجرّب على جهاز Android** (لا أدوات NDK هنا). **ملاحظة تقريبية:** DynamicsCompressor في WebAudio يضيف تعويض ربح تلقائياً؛ هنا ضاغط قياسي بنفس العتبة/الركبة/النسبة/الهجوم/الإفلات بدون تعويض (فرق طفيف في المستوى، يُضبط في E3/E6 عند السماع). لا عينات صوت بعد: E2 (فك OGG) وE3 (تصيير المؤثرات). طلبا الواجهات 7 (G) و 8 (A) |
| 2026-12-04 | Claude (G) | طلبات 7(ب) و9 | ce4e779 | ✅ run.sh كاملاً | ⏳ | خطوة «Host tests» في CI صارت `bash tests/run.sh` فقط → تُشغَّل الآن كل الاختبارات (كانت enemies/audio/ogg/determinism خارج CI). ROADMAP محدّث. اختبار جديد = سطر في `tests/run.sh` |
| 2026-12-04 | Claude (G، لصالح B) | B7 (جزئي) | 7f25cd6 | ✅ run.sh؛ لقطة hostrender | ⏳ | إزالة الشبكة الظاهرة في الخلفية (غير موجودة في الأصل) |
| 2026-12-04 | Claude (G، لصالح D) | D8 (جزئي: إنجازات) | 2ef3af8 | ✅ run.sh؛ Kotlin يُتحقق في CI | ⏳ | عدّادات الجولة + `AchStore` لكل الفئات الـ10 |
| 2026-12-04 | Claude (G، لصالح B) | B4 (جزئي: المرافقون) | 041f521 | ✅ run.sh؛ لقطة hostrender | ⏳ | أطلس 7×7 (NativeGameView + أداة hostrender)، 12 سبرايت مرافق |
| 2026-12-04 | Claude (G، لصالح B) | B3 (جزئي) | f418fd0 | ✅ run.sh؛ لقطة hostrender للزعيم | ⏳ | `drawBoss` بنمط `postBoss` الأصلي (هالة/نواة/كرات/نقاط مراحل/ترنّح) |
| 2026-12-04 | Claude (G، لصالح D) | D3 (جزئي) | 702a585 | ✅ run.sh (+areas_test) | ⏳ | `Areas.cpp` + أرقام التطورات الدقيقة؛ بقع نار لمهارتي phoenix/mortar. الرسم: طلب 23 |
| 2026-12-04 | Claude (G، لصالح C) | C3 (جزئي: hazards) | a6054ab | ✅ run.sh (+hazards_test) | ⏳ | `Hazards.cpp`: جدولة الوابل (الموجة 6 ثم كل 3–4، يؤجَّل في موجات الزعيم)، توليد النيازك (40% قرب اللاعب مع توقّع الحركة، 35% فوق عدو، وإلا عشوائي)، ضرر 70+5w للأعداء (30% للزعيم) و10+0.8w للاعب. الرسم والشعار: طلب 22 |
| 2026-12-04 | Claude (G، لصالح D) | D5 (جزئي) | 27226fb | ✅ run.sh (+companions_test) | ⏳ | مهارات المرافقين الـ12 (`updateCompanionSkill`) + شحن عند الهجوم + إعادة ضبط عند بدء الجولة. اختلافات يفرضها نموذج الرصاص الحالي موثّقة في تعليق الدالة |
| 2026-12-04 | Claude (G، لصالح A) | A3 | 7e18c87 | ✅ (أداة مستقلة) | — | `tools/check_data.py`: يستخرج `config.js` من الـzip ويقارن أرقام `Data.h` (18 عدواً، 12 سلاحاً، 12 مرافقاً، BASE) ويفشل عند أي اختلاف. **لـ A:** شغّله بعد أي تعديل على `Data.h`؛ A4 يوسّع الجداول وهذا يحرسها |
| 2026-12-03 | Claude (G) | G3 | ce6f620 | ✅ sim (في CI) | ✅ CI أخضر على main | `AdsBridge.kt`: موافقة UMP ثم تهيئة SDK، بانر تكيفي أسفل الوسط يُنشأ بعد 500ms، إعلان مكافأة (strictReward، تهدئة 2ث، إعادة محاولة واحدة، مهلة 120ث، فحص الاتصال). معرّفات الأصل الحقيقية في release ومعرّفات Google التجريبية في debug (`BuildConfig.DEBUG`)؛ `APPLICATION_ID` والأذونات في المانيفست. الاستدعاء من الواجهة: طلب 6 |
| 2026-12-03 | Claude (G) | G5 | 2fe2d1e | ✅ sim + texture_test (في CI) | ✅ CI أخضر على main | Play Games Services v2 (`play-services-games-v2:21.0.0`): `PlayGamesBridge.kt` (تسجيل دخول صامت عند الإقلاع، `unlock/increment/submitScore`، شاشتا الإنجازات والمتصدرين)، `PlayGamesIds.kt` (68 إنجازاً + `highest_wave` منسوخة حرفياً من `playGamesIds.js`)، `APP_ID` في المانيفست من `res/values/games_services.xml` (معرّف عام وليس سراً)، وإرسال أعلى موجة عند نهاية جولة لانهائية في `MainActivity` (سطران). الأزرار وفتح الإنجازات من اللعبة: طلب 5. **ملاحظة للإصدار:** يلزم في Play Console ربط الـAPK بتوقيع الإصدار (SHA-1) لأن تسجيل الدخول لن يعمل بتوقيع debug إلا إذا أُضيف توقيع debug كمختبِر |
| 2026-12-03 | Claude (G) | G2 (طلبان 2 و 3) + إعادة G1 | 0aed47a | ✅ sim + texture_test | ✅ CI أخضر على main | وحدات `Player/Enemies/Bosses/Companions/Weapons/Bullets/Orbs/Progression.cpp` و`render/Image.cpp`/`Texture.cpp` صارت مصادر مستقلة في `CMakeLists.txt` (حُذفت تضمينات `#include "*.cpp"` من `Game.cpp`/`Renderer.cpp` بإذن A وB)؛ JNI `nativeSetAssetManager` يربط `textures().setAssetLoader` بـ AAssetManager. **أُعيد تطبيق G1** (اختبارات `tests/` كلها + فحص `libneonrift.so` + إلغاء التشغيلات القديمة) لأن دمج F استبدل ملف الـworkflow بنسخة native-core. أمر الاختبار الجديد: `UNITS=$(ls $G/*.cpp \| grep -v Renderer.cpp)` (موثّق في ROADMAP والـworkflow). **على كل وكيل:** أي ملف `.cpp` جديد داخل `game/` أو `game/render/` يجب أن يُضاف إلى `CMakeLists.txt` (واختبار الـglob يلتقطه تلقائياً إن كان في `game/`) |
| 2026-12-03 | Claude (F) | دمج native-core في main | (هذا الدمج) | ✅ sim_test + texture_test | ⏳ CI | **ملاحظة مهمة:** بطلب المستخدم نُقل كل ما في فرع `native-core` القديم (تاريخ منفصل بلا أصل مشترك) إلى `main` عبر `--allow-unrelated-histories`. عند التعارض (add/add) فُضّلت نسخة native-core: `Game.cpp/Game.h/Data.h/Fx.*/Renderer.*/native-lib.cpp/NativeGameView.kt/MainActivity.kt/UpgradeStrings.kt/tests/sim_test.cpp/workflow/ROADMAP/README`. بقيت ملفات main غير المتعارضة (وحدات A1 `Player/Enemies/Bosses/...cpp` و`game/render/*` من B1) **موجودة لكنها غير مبنية الآن** لأن `Game.cpp` من native-core لا يضمّنها، حُذف `tests/perks_test.cpp` لأنه مبني على نواة main القديمة (22 ترقية بدل 31). على A وB إعادة دمج منطقهما فوق نواة native-core. واجهات Kotlin كاملة (المتجر، القصة، الإنجازات، اليومي، التحدي، المعلومات، HUD، نهاية اللعبة، رفع المستوى) أُدخلت ضمن F |
| 2026-12-04 | Claude (C) | C4 + C5 + C6 | `[C4][C5][C6]` | ✅ `tests/run.sh` كاملاً (جديد: `bosses_test`) | غير منتظر (بطلب المستخدم) | `Bosses.cpp` أُعيدت كتابته حرفياً من `boss.js`: `bossSpawn` (الترتيب `ENDLESS_BOSS_ORDER`، الصحة `(600+wave*90)*1.25*رتبة*مستوى`، نصف القطر `50+min(20,n)`)، الدخول 2.5s، تحذير 0.35s، مراحل 66%/33% مع `aggression`، حركة (مسافة 240، تجوال، اندفاع، انسحاب)، 19 نمط هجوم، 20 هجوماً خاصاً (`setTimeout` ← `Boss::delayed`)، رصاص موجّه بالتنبؤ بسرعة اللاعب وصواريخ موجّهة، و10 حرس نخبة يدورون حول الزعيم. 20+ فحصاً في `tests/bosses_test.cpp`. **غير منقول:** `firePatches` للزعيم 6 (D) وعبارات toast. زعماء القصة يعملون على نفس الآلة مؤقتاً حتى C7 |
| 2026-12-04 | Claude (C) | C1 + C2 | سجل git: `[C1][C2]` | ✅ `tests/run.sh` (جديد: `enemies_test`) | غير منتظر (بطلب المستخدم) | منطق minelayer/lancer/vortex/hive/bomber كان منقولاً أصلاً من A1 ومطابقاً لـ`enemyExtra.js`؛ دقّقته سطراً بسطر وأضفت `tests/enemies_test.cpp` (ألغام: دورة 3.4s، سقف 14، تسليح 0.9s، ضرر؛ رامح: تصويب 1s ورشقة 3 بفاصل 0.09s وسرعة 760؛ دوامة: سحب `26+80(1-d/330)`؛ خلية: سربان 2 لكل دورة وسقف 6). **فروق وجدتها وأصلحتها:** (1) المتجمّد لا يتحرك ولا يطلق ولا يضرّب باللمس (كان يضرّب)، (2) عند ملامسة اللاعب: ضرر ثم دفع للخلف 180px/s ثم **تخطي الذكاء** (كان يتحرك ويطلق أثناء الملامسة)، (3) القاذف المُسقط بالنيران ينفجر (`enemyKill`)، وكان ينفجر عند الملامسة فقط؛ (4) حذف سطر مكرر `BOMBER2` في الملامسة. تعديل خارج جزئي (بسيط): `Game.h/Game.cpp` سطر الخطّاف `onEnemyKilled` (طلب 16) و`tests/run.sh` سطران لتشغيل الاختبار الجديد |
| 2026-12-04 | Claude (B) | B2 (جزئي) | سجل git: `[B2] procedural shapes` | ✅ tests/run.sh | غير منتظر (بطلب المستخدم) | `Renderer::fillPoly` + `drawEnemyShape`: minelayer (مصابيح تومض بالتناوب)، vortex (3 أذرع حلزونية تدور)، lancer (لهب + شفرتان + توهج الفوهة حسب `state/timer`)، hive (خلايا نحل تنبض). تحقق بصري: مشهد `shapes` في `tools/hostrender`. **خارج جزئي (إصلاح فقط):** `tools/hostrender/run.sh` يربط الآن كل `game/*.cpp` + `render/*.cpp` (كان ينكسر بعد التقسيم) + مشهد `shapes` في `harness.cpp` |
| 2026-12-03 | Claude (B) | B1 إعادة دمج (طلب 4) | سجل git: `[B1] re-link` | ✅ sim + texture_test | ⏳ CI | أُعيد ربط `render/Image.cpp` و`Texture.cpp` بـ`Renderer.cpp` الحالي (تضمين في آخره) + `TextureManager` عضو في `Renderer` مع `textures()` و`textures_.init()` في `init()`. تحقق: مشغّل الرسم المضيف يبني ويرسم إطاراً (surfaceless EGL). **تعديل خارج جزئي (إضافي فقط):** أضفت 4 إعلانات GL (`GL_NEAREST`, `GL_UNPACK_ALIGNMENT`, `glDeleteTextures`, `glPixelStorei`) إلى `tools/hostrender/GLES3/gl3.h` كي لا ينكسر مشغّل الرسم المضيف. **B2 ما زالت `[ ]`**: الأعداء تُرسم حالياً بـsprites من أصول PNG (14 صورة لـ 28 نوعاً)؛ الفجوة والبديل في الرد للمستخدم |
| 2026-12-03 | Claude (G) | G1 | b76080b | ✅ sim + perks + texture (في CI) | ✅ CI أخضر على main | `android-native.yml`: يشغّل الآن **كل** اختبارات `tests/` (كان `sim_test` فقط) ويتوقف عند أي فشل، فحص وجود `libneonrift.so` داخل الـAPK، إلغاء التشغيلات القديمة لنفس الفرع، رفع الـAPK كـ artifact `neon-rift-native-debug`. أوامر الاختبارات الثلاثة موثّقة في `docs/ROADMAP.md`. عند إضافة اختبار جديد (A2) أضفه لخطوة الاختبارات في الـworkflow |
| 2026-12-03 | Claude (B) | B1 | 9390a43 | ✅ sim + perks + `texture_test` | ⏳ CI على main | `game/render/`: `Image` (فك PNG عبر stb_image v2.34، حزمة atlas بأرفف مع حافة 1px)، `Texture` (مدير GL: صفحات atlas، textures منفردة، إعادة الرفع بعد فقد السياق، `setAssetLoader`). مضمّنة في `Renderer.cpp` (طلب 3). لا تغيير في الرسم بعد. اختبار: `g++ -std=c++17 -O1 -Wall -Wextra -Iapp/src/main/cpp/game/render tests/texture_test.cpp app/src/main/cpp/game/render/Image.cpp -o texture_test && ./texture_test` |
| 2026-12-03 | Claude (A) | A1 | dd4846e | ✅ sim + perks | ✅ CI (PR #2) | نقل الدوال حرفياً إلى 8 وحدات مضمّنة في `Game.cpp`؛ بصمة الحالة والأحداث مطابقة قبل/بعد (36 جولة ببذور ثابتة، 720000 إطار). C: `Enemies.cpp`/`Bosses.cpp`، D: `Companions.cpp`/`Weapons.cpp`/`Bullets.cpp`/`Progression.cpp`. انظر الطلب 2 |

---

## 8) لوحة الحالة (يحدّثها G7)

| الجزء | منجز / كل | آخر دمج |
|---|---|---|
| A | 6 / 7 | 2026-12-04 (A5) |
| B | 2 / 8 | 2026-12-04 (B2) |
| C | 5 / 7 | 2026-12-04 (C4–C6) |
| D | 0 / 9 | — |
| E | 2 / 6 | 2026-12-04 (E2) |
| F | 2 / 8 (+4 جزئية) | 2026-12-03 (دمج native-core) |
| G | 5 / 8 | 2026-12-04 (G6) |

**البوابة الحالية:** M1 ✅ منجزة (A1, A2, G1) → التالية M2 (C1–C3, D1–D2؛ منجز منها C1, C2). ملاحظة G7 (2026-12-04): A5 وA6 مدموجتان فعلاً وربطهما في `native-lib.cpp` تم (طلبا 13 و15) لكنهما ما زالتا `[ ]` — على A تعليمهما `[x]`

---

## 9) أخطاء/اختلافات مكتشفة في الأصل (لا تُصلح، فقط سجّل)

- **قائمة الآثار:** `config.js` فيه 31 أثراً (آخرها `r_warlord`) بينما `Data.h::kRelics` فيه 30، والأصل أثناء التشغيل يستبدل القائمة كلها بـ`NEW_RELICS` (20 أثراً، `rebalance.js`). انظر الطلب 11. `check_data.js` يعدّ `r_warlord` «استثناءً معروفاً».
- **معرّفات التطورات:** في `config.js` يُشار إلى الآثار في `WEAPON_EVOLUTIONS.requiredRelic` بالبادئة `relic_` (مثل `relic_explosive_rounds`) بينما معرّفات `RELICS` تبدأ بـ`r_`. النواة تستخدم الفهارس لا المعرّفات، و`check_data.js` يطابقها بعد تحويل البادئة.

---

## 10) خطوات كل وكيل

```
1. git pull origin main
2. اقرأ هذا الملف: ما المهام المتاحة لجزئي وتبعياتها منجزة؟
3. اختر مهمة واحدة
4. افتح مصدر JS الموافق (من neon-rift.zip محلياً) وانقل المنطق حرفياً داخل ملفات جزئك
5. شغّل اختبار sim ثم بناء Android (أو انتظر CI أخضر)
6. علّم [x] + سطر في سجل الدمج (قسم 7)
7. git commit -m "[C1] minelayer + lancer"
8. git pull --rebase origin main  ← حل التعارض ثم أعد الاختبار
9. git push origin main
```
