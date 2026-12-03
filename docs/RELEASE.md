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
`versionCode` الحالي 100 (آخر رفع للّعبة الأصلية كان 26).

## 4) في Play Console
- أنشئ تطبيقاً بمعرّف `com.oussama.neonrift`، وارفع الـ`.aab` في مسار Internal testing أولاً.
- المطلوب: أيقونة 512×512، صورة مميزة 1024×500، لقطتان على الأقل، وصف قصير وطويل، سياسة خصوصية (التطبيق لا يجمع بيانات حالياً)، استبيان تصنيف المحتوى، إقرار Data safety.
- زد `versionCode` في `app/build.gradle.kts` عند كل رفع جديد.
