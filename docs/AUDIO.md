# الصوت (الجزء E) — الحالة وتسليم العمل

> ملف حالة خاص بالجزء E. المرجع العام يبقى `docs/CONVERSION_PLAN.md` (حجمه صار كبيراً فلم يُعدَّل هنا؛ تُنقل أسطر السجل أدناه إلى سجل الدمج عند أول تعديل له).

## الحالة

| المهمة | الحالة | commit |
|---|---|---|
| E1 محرك + Mixer + جسر Event | ✅ | b66adb7 + 4a376c5 |
| E2 فك OGG وتحميل `assets/sfx` | ✅ | 411ef8b |
| E3a بدائل الأصوات + اختبار تكافؤ مع Kotlin | ✅ | eb9f598 + 72401a3 + 2e8e6d4 |
| E3b ربط المؤثرات الأصلية داخل التطبيق وتسليم مؤثرات اللعبة من Kotlin إلى النواة | ✅ مدموجة، **لم تُجرَّب على جهاز** | b852d37 |
| E4 الموسيقى التكيفية | ⏳ | — |
| E5 أصوات المرافقين | ⏳ | — |
| E6 Audio Focus والخلفية والإعدادات | ⏳ | — |

**أسطر سجل الدمج (للنقل):**
- `2026-12-04 | Claude (E) | E3a | 2e8e6d4 | ✅ audio_test (ASan+UBSan) + ogg_test | ⏳ CI | fallbackFor + Mixer::applyFallbacks + اختبار تكافؤ مع الأصوات الثمانية التي كان يشغّلها GameAudio.kt.`
- `2026-12-04 | Claude (E، بطلب المستخدم) | E3b | b852d37 | ✅ audio_test/ogg_test (لم تُلمس) | ⏳ CI (دُمج دون انتظاره بطلب المستخدم؛ لا أدوات Android هنا) | native-lib: readAsset مشتركة بين الخامات والصوت، تحميل bank الصوت + البدائل مرة واحدة في nativeInit (g_sfxLoaded)، start أو resume للمحرك، JNI ثابت NativeAudio (nativeActive/Settings/Pause/Resume). Kotlin: NativeAudio.kt جديد على نمط NativePlatform، وGameAudio.events تتوقف حين NativeAudio.active() (SoundPool احتياطاً)، وapplySettings/pause/resume تمرّر للنواة. تُرك click وweapon_swap على SoundPool (أصوات واجهة). فُحصت صياغة native-lib المعدّلة على المضيف بمقتبسات JNI: لا أخطاء إضافية عن النسخة الأصلية. Kotlin لم يُبنَ.`

## ما فعلته E3b وكيف يُتحقق منه على الجهاز

1. `native-lib.cpp`: `readAsset` (دالة مشتركة) تقرأ من `AAssetManager`؛ `nativeInit` تحمّل `assets/sfx` عبر `loadSfxBank` ثم `applyFallbacks()` مرة واحدة (`std::atomic<bool> g_sfxLoaded`)، وتبدأ المحرك أو تستأنفه إن كان موجوداً.
2. JNI ثابت جديد في `NativeAudio.kt`: `nativeActive` (البنك محمّل والمجرى يعمل)، `nativeSettings(on, vol)`، `nativePause`، `nativeResume`. (أضاف G لاحقاً `nativeHold` فوقها للإعلانات.)
3. `GameAudio.kt`: `events(bits)` تعود فوراً عندما `NativeAudio.active()`؛ وإلا يبقى SoundPool كما كان (أجهزة Android 24–25 أو فشل المجرى). `applySettings()` تمرّر (الصوت، مستوى المؤثرات)؛ و`pause()`/`resume()` تمرّران للنواة.
4. **قائمة تحقق الجهاز:**
   - المؤثرات تُسمع مرة واحدة (لا تضاعف بين SoundPool والنواة).
   - تتوقف عند الذهاب للخلفية وتعود عند الرجوع.
   - مفتاح «الصوت» وشريط الحجم يؤثران فوراً.
   - سجل logcat فيه `sfx bank: 10 sounds`.
   - على جهاز بلا AAudio (API ≤ 25) تبقى الأصوات عبر SoundPool.

## ما أُنجز في E3a

- `AudioConfig.h::fallbackFor`: الأسلحة الـ12 و`shoot_big` ← `shoot`؛ `crit` و`boss_hit` ← `hit`؛ `gameover` ← `player_hurt`؛ `heal` و`extra_pickup` ← `xp`؛ `explode` ← `enemy_die`. الملف الحقيقي للصوت يتقدّم دائماً على البديل.
- `Mixer::applyFallbacks()` تملأ الفراغات فقط وتُرجع عددها، وتكرارها آمن.
- `tests/audio_test.cpp`: اختبار البدائل، واختبار تكافؤ على `assets/sfx` الحقيقية.
- `loadSfxBank` لم تُعدَّل (`ogg_test` يتوقع أن `WeaponRift` بلا ملف يُسقَط).

## ملاحظات للمراحل القادمة

- الملفات الموجودة في `assets/sfx`: boss_die, boss_spawn, click, enemy_die, hit, level, player_hurt, shoot, weapon_swap, xp (10). الباقي من جدول الأصل (77 صوتاً) بلا ملفات؛ الحل الأمثل نقل المولِّد البرمجي في `audio.js::_renderSfx` أو توليد ملفات OGG منه.
- الموسيقى: في المستودع 3 مقاطع فقط (`boss_a` و`game_a` و`menu_a`) من 15 في الأصل (نسخ calm/rhythm والفوز والهزيمة ناقصة). الملفات الثنائية لا تُرفع عبر الموصل المستخدم هنا ويجب إضافتها يدوياً. E4 ينقل تشغيل الموسيقى إلى `MusicSource` في الـ Mixer (البث عبر `stb_vorbis`).
- الضاغط تقريبي: `DynamicsCompressor` في WebAudio يضيف تعويض ربح تلقائياً، والنسخة هنا ضاغط قياسي بلا تعويض (يُضبط بالسمع).
- `AudioEngine`: لا قفل بين خيط الواجهة (pause/resume) وخيط GL (start) وخيط إعادة فتح المجرى عند الخطأ؛ المخاطرة ضعيفة لكن يُستحسن إضافة `std::mutex` داخلياً في E6.
- OpenSL ES للإصدارات 24–25 مؤجّل (E1b): `AudioEngine` يستخدم AAudio عبر `dlopen` فقط، ويبقى SoundPool احتياطاً هناك.

## تشغيل الاختبارات

```
bash tests/run.sh          # يشمل audio_test و ogg_test
```
