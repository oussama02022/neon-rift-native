# نشر Neon Rift على Google Play

## 1) إنشاء مفتاح التوقيع (مرة واحدة، احتفظ به بأمان — فقدانه يمنع تحديث التطبيق)
```
keytool -genkeypair -v -keystore neon-rift.jks -alias neonrift -keyalg RSA -keysize 2048 -validity 10000
base64 -w0 neon-rift.jks > neon-rift.jks.b64
```
## 2) أسرار GitHub (Settings → Secrets and variables → Actions)
| الاسم | القيمة |
|---|---|
| `NEON_KEYSTORE_BASE64` | محتوى `neon-rift.jks.b64` |
| `NEON_KEYSTORE_PASSWORD` | كلمة مرور الملف |
| `NEON_KEY_ALIAS` | `neonrift` |
| `NEON_KEY_PASSWORD` | كلمة مرور المفتاح |

## 3) البناء
Actions → **Release Build (AAB + APK)** → Run workflow. الناتج `neon-rift-release` فيه `.aab` (للرفع إلى Play) و`.apk`.

## 4) في Play Console
- أنشئ تطبيقاً بمعرّف `com.oussama.neonrift`، وارفع الـ`.aab` في مسار Internal testing أولاً.
- المطلوب: أيقونة 512×512، صورة مميزة 1024×500، لقطتان على الأقل، وصف قصير وطويل، سياسة خصوصية (التطبيق لا يجمع بيانات حالياً)، استبيان تصنيف المحتوى، إقرار Data safety.
- زد `versionCode` في `app/build.gradle.kts` عند كل رفع جديد.
