# Neon Rift → Native C++ — خارطة المراحل

اللعبة الأصلية: ~64,000 سطر JS (PixiJS + DOM UI + 12 لغة + صوت). التحويل على مراحل:

| # | المرحلة | الحالة |
|---|---------|--------|
| 0 | هيكل Android + شاشة التحميل/اللغة/القائمة (Kotlin) + CI | ✅ منجزة |
| 1 | **نواة C++ منظمة**: فصل المحاكاة (`game/Game`) عن الرسم (`game/Renderer`) وعن JNI، بيانات في `Data.h`، اختبار headless على الجهاز المضيف | ✅ هذه الدفعة |
| 1.5 | **طبقة بصرية**: biomes (5 بيئات كل 10 موجات مع انتقال ووميض)، خلفية بـ3 طبقات parallax وجسيمات البيئة ومعالم (كوكب/شمس/قمر/ثقب)، رسم batched مع توهج additive، رصاص لكل سلاح بلون وخط أثر، جسيمات الضرب/القتل/موجات صدمة، اهتزاز الشاشة، وميض الضرر، أثر دخان للصاروخ ولهب | ✅ هذه الدفعة |
| 2a | **التقدّم**: أوربات XP من كل قتل (قيم `ENEMY_TYPES.val`) مع مغناطيس ودمج، منحنى المستويات الأصلي، شاشة اختيار ترقية (9 ترقيات دائمة: overclock/caliber/reactor/armor/multishot/magnet/crit/critdmg/giant)، ضربات حرجة، شريط XP | ✅ هذه الدفعة |
| 2b | **ترقيات مؤقتة** (pierce/lifesteal/explosive/homing/regen/xpboost + duration)، أعداء healer/ghost/elite/dasher، شاشة game over بإحصائيات وإعادة، إصلاح وحدات حركة الأعداء البعيدين والزعيم | ✅ هذه الدفعة |
| 2c | المتبقي من المرحلة 2: أعداء minelayer/vortex/lancer/hive/bomber الانفجاري، الـ perks (streak/brainchip/plating/adrenaline/blades/scavenger/surge/orbmagnet/luck) والنووي، ندرة الترقيات (common..legendary) | ⬜ |
| 3 | الزعماء (18)، المرافقون (12) بمهاراتهم، الأسلحة الثانوية والتطورات، الـ relics، الـ biomes ومؤثرات الرسم | ⬜ |
| 4 | واجهة native: رسم نصوص (atlas/FreeType) + i18n (12 لغة)، HUD كامل، المتجر، الإعدادات، الحفظ (save/meta) | ⬜ |
| 5 | الصوت (Oboe/AAudio + ogg)، الموسيقى التكيفية، التحديات اليومية، Play Games، الإعلانات، الأداء والإصدار | ⬜ |

## ملاحظات سلوك موروثة من النموذج الأولي (للتصحيح في المرحلة 2)
- الإطلاق الثانوي مرتبط بوجود أعداء عاديين؛ لا يطلق النار على الزعيم وحده.
- الموت يعيد التشغيل مباشرة (لا شاشة game over بعد).
- الأعداء ينقصهم minelayer و lancer، والزعماء كلهم دائرة بسيطة.

## اختبار النواة محلياً
```
g++ -std=c++17 -O1 -Wall -Wextra -Iapp/src/main/cpp/game tests/sim_test.cpp app/src/main/cpp/game/Game.cpp app/src/main/cpp/game/Fx.cpp -o sim_test && ./sim_test
g++ -std=c++17 -O1 -Wall -Wextra -Iapp/src/main/cpp/game tests/perks_test.cpp app/src/main/cpp/game/Game.cpp -o perks_test && ./perks_test
g++ -std=c++17 -O1 -Wall -Wextra -Iapp/src/main/cpp/game/render tests/texture_test.cpp app/src/main/cpp/game/render/Image.cpp -o texture_test && ./texture_test
```
(CI `.github/workflows/android-native.yml` يشغّل الثلاثة تلقائياً ثم يبني الـAPK ويرفعه كـ artifact باسم `neon-rift-native-debug`.)

## إصلاح مهم في هذه الدفعة
النموذج الأولي كان يرسم الإحداثي x كأنه NDC مباشرة بينما المحاكاة تستخدم x∈[-aspect,aspect]، فكان الرسم منضغطاً أفقياً (ومؤشر الصحة خارج الشاشة). الرسم الآن يحوّل world→بكسل بشكل موحّد (`Renderer::toPx`).
