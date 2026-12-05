# الصوت (الجزء E) — الحالة وتسليم العمل

> ملف حالة خاص بالجزء E. المرجع العام يبقى `docs/CONVERSION_PLAN.md` (حجمه صار كبيراً فلم يُعدَّل هنا؛ تُنقل أسطر السجل أدناه إلى سجل الدمج عند أول تعديل له).

## الحالة

| المهمة | الحالة | commit |
|---|---|---|
| E1 محرك + Mixer + جسر Event | ✅ | b66adb7 + 4a376c5 |
| E2 فك OGG وتحميل `assets/sfx` | ✅ | 411ef8b |
| E3a بدائل الأصوات + اختبار تكافؤ مع Kotlin | ✅ | eb9f598 + 72401a3 + 2e8e6d4 |
| E3b ربط المؤثرات الأصلية داخل التطبيق وتسليم مؤثرات اللعبة من Kotlin إلى النواة | ✅ مدموجة، **لم تُجرَّب على جهاز** | b852d37 |
| E3c توليد المؤثرات الأصلية برمجياً (77 صوتاً + متغيّرات كل عدو/قدرة) | ✅ مدموجة، **لم تُسمع على جهاز** | 30a9d51 + c3d8141 + e40f767 + f73b894 + 02055f3 |
| E4 الموسيقى التكيفية | ⏳ | — |
| E5 أصوات المرافقين | ⏳ | — |
| E6 Audio Focus والخلفية والإعدادات | ⏳ (F أضاف جزءاً منها: Audio Focus في `GameAudio`) | — |

E3 (المؤثرات المرتبطة بـ `EvType`) تُعتبر مكتملة بـ E3a+b+c من جهة الكود والاختبارات المضيفة.

**أسطر سجل الدمج (للنقل):**
- `2026-12-04 | Claude (E) | E3a | 2e8e6d4 | ✅ audio_test (ASan+UBSan) + ogg_test | ⏳ CI | fallbackFor + Mixer::applyFallbacks + اختبار تكافؤ مع الأصوات الثمانية التي كان يشغّلها GameAudio.kt.`
- `2026-12-04 | Claude (E، بطلب المستخدم) | E3b | b852d37 | ✅ audio_test/ogg_test (لم تُلمس) | ⏳ CI (دُمج دون انتظاره بطلب المستخدم؛ لا أدوات Android هنا) | native-lib: readAsset مشتركة بين الخامات والصوت، تحميل bank الصوت مرة واحدة في nativeInit (g_sfxLoaded)، start أو resume للمحرك، JNI ثابت NativeAudio (nativeActive/Settings/Pause/Resume). Kotlin: NativeAudio.kt جديد، وGameAudio.events تتوقف حين NativeAudio.active() (SoundPool احتياطاً)، وapplySettings/pause/resume تمرّر للنواة. click وweapon_swap بقيا على SoundPool. Kotlin لم يُبنَ.`
- `2026-12-05 | Claude (E، بطلب المستخدم) | E3c | e40f767 (+ f73b894, 02055f3) | ✅ tests/run.sh كاملاً على head (synth_test جديد؛ ogg_test/audio_test محدّثان) | ⏳ CI | audio/SfxSynth.{h,cpp}: نقل مولِّد audio.js إلى C++ (نغمات sine/square/saw/triangle بـ PolyBLEP، ضجيج مرشَّح بمرشحات Biquad بصيغ WebAudio، غلاف _env، _trimBuf، جدول _S كاملاً، _DIE لكل عدو، مفاتيح الزعماء والمرافقين بتجزئة FNV). loadSfxBank تُكمل المصرف بـ synthMissingSfx بعد ملفات assets/sfx (الملف الحقيقي يتقدّم)، فلم يلزم تعديل native-lib. أُضيف SfxSynth.cpp إلى CMakeLists. مقارنة مع الملفات العشرة المصيَّرة من الأصل: المدة ±40ms، RMS ضمن ±17%، المركز الطيفي ضمن ~5% (والاختبار يفرضها). التصيير كله ~27ms على المضيف. جلسة أخرى أضافت فوقه أصوات dash وextra_event؛ وبعدها أصلحتُ عدّ synth_test (حدّ أدنى بدل رقم ثابت) بعد أن كسر main.`

## ما فعلته E3b وكيف يُتحقق منه على الجهاز

1. `native-lib.cpp`: `readAsset` (دالة مشتركة) تقرأ من `AAssetManager`؛ `nativeInit` تحمّل المصرف عبر `loadSfxBank` ثم `applyFallbacks()` مرة واحدة (`std::atomic<bool> g_sfxLoaded`)، وتبدأ المحرك أو تستأنفه إن كان موجوداً.
2. JNI ثابت في `NativeAudio.kt`: `nativeActive` (البنك محمّل والمجرى يعمل)، `nativeSettings(on, vol)`، `nativePause`، `nativeResume`. (أضاف G لاحقاً `nativeHold` للإعلانات.)
3. `GameAudio.kt`: `events(bits)` تعود فوراً عندما `NativeAudio.active()`؛ وإلا يبقى SoundPool (أجهزة Android 24–25 أو فشل المجرى). `applySettings()` و`pause()`/`resume()` تمرّر للنواة.
4. **قائمة تحقق الجهاز:**
   - المؤثرات تُسمع مرة واحدة (لا تضاعف بين SoundPool والنواة).
   - تتوقف عند الخلفية وتعود عند الرجوع؛ مفتاح الصوت وشريط الحجم يؤثران فوراً.
   - logcat فيه `sfx bank: 10 sounds`.
   - الأسلحة الـ12 تُسمع مختلفة عن بعضها (من E3c)، وكل نوع عدو له صوت موته.
   - زمن بدء اللعبة لا يزداد بشكل محسوس (التوليد ~27ms على المضيف؛ الجهاز أبطأ لكنه مرة واحدة).
   - على جهاز بلا AAudio (API ≤ 25) تبقى الأصوات عبر SoundPool.

## ما أُنجز في E3a/E3c

- `AudioConfig.h::fallbackFor` + `Mixer::applyFallbacks()`: ما زالا موجودين كشبكة أمان، لكن بعد E3c لا يبقى صوت بلا عيّنة (يُملأ كل شيء بالتوليد) فعدد ما تملؤه 0.
- `Mixer::hasSample(id, variant)` للتحقق من وجود عيّنة بعينها.
- `synthSfx(id, who, out)` يولّد صوتاً واحداً؛ `synthMissingSfx(mixer)` يملأ الفراغات + متغيّرات `enemy_die` (18 نوعاً) و`extra_pickup` (14 نوعاً) و`extra_event`.
- العشوائية (`_rv` والضجيج) من مولّد مبذور باسم الصوت: كل تصيير قابل للتكرار بدقة (والاختبار يفرض ذلك).
- لم أنقل: التنويعات العشوائية المتعددة للصوت الواحد (`_VAR`: نسختان لـ shoot/hit/weapon_smg) لأن الـ Mixer يعطي ±5% تنويعاً بالنغمة؛ ولا `freeze` و`biome_toxic` (لا يوجد لهما `Sfx` في الجدول).

## ملاحظات للمراحل القادمة

- الموسيقى: في المستودع 3 مقاطع فقط (`boss_a` و`game_a` و`menu_a`) من 15 في الأصل (نسخ calm/rhythm والفوز والهزيمة ناقصة)، والموسيقى تُشغَّل الآن بـ `MediaPlayer` في Kotlin خارج الـ Mixer، فلا يُخفضها صوت الزعيم كما في الأصل. E4 ينقلها إلى `MusicSource` في الـ Mixer: فك كامل إلى int16 في خيط خلفي (الأصل أيضاً يبقي 3 مقاطع مفكوكة في الذاكرة)، تقاطع تلاشٍ 0.8ث للقائمة/اللعب و0.3ث للباقي، حفظ موضع مقطوعة اللعب عند الزعيم واستئنافها بعده، نمط calm/rhythm باسم الملف مع الرجوع للكلاسيكي إن غاب. يحتاج JNI جديداً (بدء/إيقاف/إعدادات) وتعديلاً في `GameAudio.kt`.
- الملفات الثنائية لا تُرفع عبر الموصل المستخدم هنا ويجب إضافتها يدوياً.
- الضاغط تقريبي: `DynamicsCompressor` في WebAudio يضيف تعويض ربح تلقائياً، والنسخة هنا ضاغط قياسي بلا تعويض (يُضبط بالسمع).
- `AudioEngine`: لا قفل بين خيط الواجهة (pause/resume) وخيط GL (start) وخيط إعادة فتح المجرى عند الخطأ؛ المخاطرة ضعيفة لكن يُستحسن إضافة `std::mutex` داخلياً في E6.
- OpenSL ES للإصدارات 24–25 مؤجّل (E1b): `AudioEngine` يستخدم AAudio عبر `dlopen` فقط، ويبقى SoundPool احتياطاً هناك.

## تشغيل الاختبارات

```
bash tests/run.sh          # يشمل audio_test و ogg_test و synth_test
```

المستودع صار عاماً، فيمكن استنساخه مباشرة وتشغيل `tests/run.sh` على أي commit (نجح كاملاً على 02055f3).
