# نشر Neon Rift على Google Play

## 1) مفتاح التوقيع = نفس مفتاح اللعبة الأصلية (لا تُنشئ مفتاحاً جديداً)
التحديث على Google Play يشترط نفس المفتاح. الملف `keystore2.txt` هو نفسه ملف المفتاح بصيغة base64 (alias = `neonrift`)، لا حاجة لتحويله.
**لا ترفع أي مفتاح أو كلمة مرور إلى المستودع** (`.gitignore` يمنع ذلك)؛ تُحفظ في أسرار GitHub فقط.

## 2) أسرار GitHub (Settings → Secrets and variables → Actions → New repository secret) في هذا المستودع
| الاسم | القيمة |
|---|---|
| `KEYSTORE_BASE64` | محتوى `keystore2.txt` كما هو |
| `KEYSTORE_PASSWORD` | `storePassword` من ملف كلمات المرور |
| `KEY_PASSWORD` | `keyPassword` من ملف كلمات المرور |
(الاسم القديم `NEON_KEYSTORE_*` ما زال مقبولاً؛ و`NEON_KEY_ALIAS` اختياري، الافتراضي `neonrift`.)

## 3) البناء
Actions → **Release Build (AAB + APK)** → Run workflow. الناتج **مسودة Release خاصة** (تظهر فقط لمن لديه صلاحية كتابة) فيها `.aab` (للرفع إلى Play) و`.apk`. في سجل البناء تظهر بصمة الشهادة SHA1/SHA256 لمقارنتها بالتطبيق الأصلي في Play Console.
`versionCode` الحالي 27 والإصدار الظاهر 4.1 (آخر رفع للّعبة الأصلية كان 26).

## 4) في Play Console
- أنشئ تطبيقاً بمعرّف `com.oussama.neonrift`، وارفع الـ`.aab` في مسار Internal testing أولاً.
- المطلوب: أيقونة 512×512، صورة مميزة 1024×500، لقطتان على الأقل، وصف قصير وطويل، سياسة خصوصية (التطبيق لا يجمع بيانات حالياً)، استبيان تصنيف المحتوى، إقرار Data safety.
- زد `versionCode` في `app/build.gradle.kts` عند كل رفع جديد.

## 5) قبل أول إصدار (قائمة G8)
1. **بصمة الشهادة:** احسب SHA-256 لشهادة مفتاح الإصدار: `keytool -list -v -keystore <ملف المفتاح> -alias neonrift` ثم انسخ قيمة `SHA256` بحروف صغيرة وبلا نقطتين رأسيتين إلى `SecurityGuard.EXPECTED_CERT_SHA256` في `app/src/main/java/com/oussama/neonrift/SecurityGuard.kt`. إن بقيت فارغة فحص توقيع الـAPK معطّل. (إن رُفع التطبيق إلى Play App Signing فالشهادة التي يراها الجهاز هي شهادة Google لا شهادتك: خذ البصمة من Play Console ← App integrity.)
2. **منتجات الشراء:** فعّل في Play Console المنتجات الأربعة (استهلاكية) بالمعرّفات `shards_150` و`shards_300` و`shards_500` و`shards_1100`، وإلا يفشل `BillingBridge` بـ`not_ready`.
3. **جرّب نسخة الإصدار قبل الرفع:** R8 مفعّل (`isMinifyEnabled`) ولا يُبنى إلا في `release.yml` اليدوي، فلا يغطّيه CI العادي. ثبّت الـAPK الموقّع من المسودة وتحقق: القائمة ← جولة 60 ثانية ← ترقية ← موت ← إعادة، ثم شراء تجريبي من حساب اختبار، ثم صوت وإعلان. أي انهيار يظهر هنا فقط يعني قاعدة ناقصة في `proguard-rules.pro`.
4. **Smoke Test (من الخطة):** تشغيل ← قائمة ← جولة 60 ثانية بلا انهيار ← Home ثم عودة ← FPS ≥ 30.
5. زد `versionCode` عند كل رفع.

