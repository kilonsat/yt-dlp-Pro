# yt-dlp Pro (Windows & Android)

واجهة رسومية مفتوحة المصدر لتشغيل **`yt-dlp`** و **`ffmpeg`** محليًا، متوفرة بنسختين:
- **نسخة الحاسوب (Windows):** مبنية بلغة **C++ (Win32 API)** وتُجمّع عبر `build.bat` مع دعم أداة إزالة التثبيت `uninstall.cpp` وأيقونة `app.ico`.
- **نسخة الهاتف (Android):** مبنية بلغة **Kotlin** وواجهة **Jetpack Compose** مع بناء تلقائي عبر **GitHub Actions**.

A fast, open-source GUI wrapper around **`yt-dlp`** and **`ffmpeg`**, available for both **Windows (Native C++ / Win32)** and **Android (Kotlin / Jetpack Compose)**.

---

## ✨ المميزات المشتركة (Features)

- **تنزيل الفيديو والصوت:** اختيار دقة الفيديو (`الأفضل`, `1080p`, `720p`, `480p`) أو استخراج الصوت بصيغ (`MP3`, `M4A`, `FLAC`).
- **قصّ المقاطع (Clip):** تحميل جزء محدد من الفيديو بتحديد وقت البداية والنهاية (مثال: `00:30` إلى `01:45`).
- **قوائم التشغيل (Playlists):** دعم تنزيل قائمة تشغيل كاملة أو فيديو منفرد.
- **البيانات الوصفية والترجمة:** دمج الصورة المصغّرة تلقائيًا، حفظها كملف منفصل، وتضمين الترجمة (`ar` / `en`).
- **إدارة قائمة الانتظار:** تنزيل عدة ملفات بالتوازي مع إمكانية الإيقاف المؤقت والاستئناف وعرض **السرعة** و**الوقت المتبقي (ETA)**.
- **إعدادات محفوظة:** تحديد الحد الأقصى لسرعة التنزيل، عدد التنزيلات المتوازية، تفضيل ترميز `H.264`، والتنبيه الصوتي عند الاكتمال.
- **تحديث مدمج:** تحديث نواة `yt-dlp` بضغطة زر من داخل التطبيق.

---

## 💻 أولًا: نسخة الحاسوب — Windows (C++ Win32)

### طريقة التجميع
شغّل ملف **`build.bat`** مباشرة في مجلد نسخة الحاسوب لتجميع البرنامج وأداة الإزالة وتضمين الأيقونة والموارد.

### مسار الحفظ الافتراضي (Windows)
- **الفيديوهات:** `%USERPROFILE%\Downloads\YtDlpPro\Videos`
- **الصوتيات:** `%USERPROFILE%\Downloads\YtDlpPro\Music`

---

## 📱 ثانيًا: نسخة الهاتف — Android (Kotlin & Compose)

### طريقة بناء ملف الـ APK عبر GitHub Actions
1. ارفع التعديلات إلى الفرع `main` أو ادخل إلى تبويب **Actions** في المستودع.
2. اختر **Build APK** من القائمة الجانبية، ثم اضغط **Run workflow**.
3. بعد نجاح البناء، افتح التشغيل ونزّل حزمة **`YtDlpPro-APK`** من قسم **Artifacts**.
4. فك الضغط وثبّت `app-debug.apk` على هاتفك.

### مسار الحفظ الافتراضي (Android)
- **الفيديوهات:** `Download/YtDlpPro/Videos`
- **الصوتيات:** `Download/YtDlpPro/Music`

---

## 📁 هيكل المستودع (Repository Structure)

```text
├── .github/
│   └── workflows/
│       └── build-apk.yml        # البناء التلقائي لنسخة الأندرويد عبر GitHub Actions
├── windows/                     # أو مجلد نسخة الحاسوب الخاص بك
│   ├── app.cpp                  # الكود الرئيسي لنسخة Windows
│   ├── uninstall.cpp            # كود إزالة التثبيت
│   ├── app.ico                  # أيقونة التطبيق
│   └── build.bat                # سكريبت التجميع لنسخة Windows
├── app/
│   ├── app.ico                  # أيقونة نسخة الأندرويد
│   ├── build.gradle.kts
│   └── src/main/
│       ├── AndroidManifest.xml
│       └── java/com/ytdlppro/app/
│           └── MainActivity.kt
├── build.gradle.kts
├── settings.gradle.kts
├── gradle.properties
└── README.md (System Tray) ومراقب سرعة الشبكة الحي.
- خيار التثبيت في النظام أو التشغيل المحمول (Portable) دون تثبيت.
```
### طريقة الترجمة والبناء (Compilation)
باستخدام **MinGW-w64 (`g++`)**:
```bash
g++ -std=c++17 -O2 -municode -mwindows -static -o YtDlpPro.exe app.cpp -lgdi32 -luser32 -lshell32 -lole32 -luuid -ladvapi32 -liphlpapi
```
