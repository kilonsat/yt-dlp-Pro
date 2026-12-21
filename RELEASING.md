# إصدار نسخة موقّعة

## مرة واحدة: إنشاء مفتاح التوقيع
```bash
keytool -genkeypair -v -keystore release.jks -alias ytdlppro \
  -keyalg RSA -keysize 4096 -validity 10000
```
**احتفظ بالملف `release.jks` وكلمات المرور في مكان آمن خارج المستودع.**
إذا ضاع المفتاح فلن تستطيع تحديث التطبيق المثبَّت عند المستخدمين، وسيحتاجون لإلغاء تثبيته.

## مرة واحدة: إضافة الأسرار في GitHub
Settings ← Secrets and variables ← Actions ← New repository secret:

| السر | القيمة |
|---|---|
| `KEYSTORE_BASE64` | ناتج `base64 -w0 release.jks` (على macOS: `base64 -i release.jks`) |
| `KEYSTORE_PASSWORD` | كلمة مرور الـ keystore |
| `KEY_ALIAS` | `ytdlppro` (أو ما اخترته) |
| `KEY_PASSWORD` | كلمة مرور المفتاح |

## كل إصدار
```bash
git tag v2.4
git push origin v2.4
```
يبني سير العمل `Release APK` ثلاثة ملفات (arm64-v8a وarmeabi-v7a وuniversal)، ويتحقق من توقيعها،
وينشرها في صفحة Releases. اسم الإصدار يؤخذ من الوسم، ورقم الإصدار الداخلي من رقم تشغيل سير العمل.

## إن سبّب R8 مشكلة
- أثناء البناء ("Missing classes"): انسخ محتوى `app/build/outputs/mapping/release/missing_rules.txt` إلى `app/proguard-rules.pro`.
- أثناء التشغيل (انهيار في الإصدار فقط): شغّل `Release APK` يدويًا (Run workflow) وأوقف خيار `minify`.

## بناء محلي
`gradle assembleRelease` يوقّع بمفتاح التطوير إن لم يكن `KEYSTORE_FILE` مضبوطًا، ولا يصلح للنشر.
