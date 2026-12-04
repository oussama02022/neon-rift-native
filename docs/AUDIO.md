# الصوت (الجزء E) — الحالة وتسليم العمل

> ملف حالة خاص بالجزء E. المرجع العام يبقى `docs/CONVERSION_PLAN.md` (حجمه صار كبيراً فلم يُعدَّل هنا؛ يُنقل السطر أدناه إلى سجل الدمج عند أول تعديل له).

## الحالة

| المهمة | الحالة | commit |
|---|---|---|
| E1 محرك + Mixer + جسر Event | ✅ | b66adb7 + 4a376c5 |
| E2 فك OGG وتحميل `assets/sfx` | ✅ | 411ef8b |
| E3a بدائل الأصوات + اختبار تكافؤ مع Kotlin | ✅ | eb9f598 + 72401a3 + 2e8e6d4 |
| E3b ربط المؤثرات الأصلية داخل التطبيق وإيقاف مؤثرات Kotlin | ⏳ (لم يُنفَّذ: لا يمكن اختباره بدون بناء Android) | — |
| E4 الموسيقى التكيفية | ⏳ | — |
| E5 أصوات المرافقين | ⏳ | — |
| E6 Audio Focus والخلفية والإعدادات | ⏳ | — |

**سطر سجل الدمج (للنقل):** `2026-12-04 | Claude (E) | E3a | 2e8e6d4 | ✅ audio_test (ASan+UBSan) + ogg_test | ⏳ CI | fallbackFor + Mixer::applyFallbacks + اختبار تكافؤ مع الأصوات الثمانية التي كان يشغّلها GameAudio.kt. لا يغيّر سلوك التطبيق بعد (لم يُربط).`

## ما أُنجز في E3a

- `AudioConfig.h::fallbackFor`: الأسلحة الـ12 و`shoot_big` ← `shoot`؛ `crit` و`boss_hit` ← `hit`؛ `gameover` ← `player_hurt`؛ `heal` و`extra_pickup` ← `xp`؛ `explode` ← `enemy_die`. الملف الحقيقي للصوت يتقدّم دائماً على البديل.
- `Mixer::applyFallbacks()` تملأ الفراغات فقط وتُرجع عددها، وتكرارها آمن.
- `tests/audio_test.cpp`: اختبار البدائل، واختبار تكافؤ على `assets/sfx` الحقيقية: كل حدث كان يُصدر صوتاً في Kotlin ما زال يُصدره عبر `AudioBridge`.
- `loadSfxBank` لم تُعدَّل (`ogg_test` يتوقع أن `WeaponRift` بلا ملف يُسقَط).

## E3b — خطوات الربط (لم تُنفَّذ بعد)

الوضع الحالي: `native-lib.cpp` يشغّل المحرك والجسر لكن بلا عيّنات (صامت)، و`GameAudio.kt` يشغّل المؤثرات عبر `SoundPool` بقراءة `nativeSfx()`.

1. `native-lib.cpp` في `nativeInit` بعد ضبط محمّل الأصول وقبل بدء المحرك، مرة واحدة فقط (`static bool g_sfxLoaded`):
   ```cpp
   const int n = neon::audio::loadSfxBank(readAsset, g_mixer);  // readAsset = نفس دالة قراءة AAssetManager
   g_mixer.applyFallbacks();
   g_sfxLoaded = n > 0;
   ```
   وتغيير بدء المحرك إلى: إن لم يكن يعمل `start()` وإلا `resume()` (لأن الإيقاف المؤقت يُبقي المجرى).
2. JNI جديد: `nativeActive()` ← `g_engine.running() && g_sfxLoaded`، و`nativeSettings(on, vol)` ← `setEnabled`/`setSfxVolume`، و`nativePause()` و`nativeResume()`. (دوال `NativeGameView_nativeAudio*` موجودة لكن Kotlin لا يعلنها.)
3. Kotlin: كائن `NativeAudio` (يستدعي `System.loadLibrary("neonrift")` داخل try/catch ويعلن الدوال الأربع كـ `external`)، ثم في `GameAudio.kt`: `events(bits)` لا تفعل شيئاً إذا كان `NativeAudio.active()`، و`applySettings()` تمرّر `(sound, sfxVolume/100f)`، و`pause()`/`resume()` تستدعيان النظيرين الأصليين. تبقى `click()` و`weaponSwap()` على SoundPool (أصوات واجهة).
4. التحقق على الجهاز: لا تُسمع المؤثرات مضاعفة، وتختفي المؤثرات عند الخلفية، وتعود بعد الاستئناف، ويعمل مفتاح الصوت وشريط الحجم.

## معلومات للمراحل القادمة

- الملفات الموجودة في `assets/sfx`: boss_die, boss_spawn, click, enemy_die, hit, level, player_hurt, shoot, weapon_swap, xp (10). الباقي من جدول الأصل (77 صوتاً) بلا ملفات؛ الحل الأمثل نقل المولِّد البرمجي في `audio.js::_renderSfx` أو توليد ملفات OGG منه.
- الموسيقى: في المستودع 3 مقاطع فقط (`boss_a` و`game_a` و`menu_a`) من 15 في الأصل (نسخ calm/rhythm والفوز والهزيمة ناقصة). الملفات الثنائية لا تُرفع عبر الموصل المستخدم هنا ويجب إضافتها يدوياً.
- الضاغط تقريبي: `DynamicsCompressor` في WebAudio يضيف تعويض ربح تلقائياً، والنسخة هنا ضاغط قياسي بلا تعويض (يُضبط بالسمع).
- OpenSL ES للإصدارات 24–25 مؤجّل (E1b): `AudioEngine` يستخدم AAudio عبر `dlopen` فقط، ويبقى SoundPool احتياطاً هناك.

## تشغيل الاختبارات

```
bash tests/run.sh          # يشمل audio_test و ogg_test
```
