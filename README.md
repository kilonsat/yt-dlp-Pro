# yt-dlp Pro (Windows & Android)

واجهة رسومية مفتوحة المصدر لتشغيل **`yt-dlp`** و **`ffmpeg`** محليًا، بنسختين:

- **Windows:** C++ (Win32 API)، ملف تنفيذي واحد بلا مكتبات إضافية.
- **Android:** Kotlin و Jetpack Compose.

An open-source GUI for **`yt-dlp`** and **`ffmpeg`**, for **Windows (native C++ / Win32)** and **Android (Kotlin / Jetpack Compose)**.

---

## ✨ المميزات

**في النسختين**
- **فيديو وصوت:** دقة `الأفضل` أو `1080p` أو `720p` أو `480p`، أو استخراج الصوت بصيغ `MP3` و `M4A` و `FLAC`.
- **قصّ المقاطع:** تحميل جزء من الفيديو بتحديد وقت البداية والنهاية (مثل `00:30` إلى `01:45`).
- **قوائم التشغيل:** قائمة كاملة أو فيديو منفرد.
- **الصورة المصغّرة والترجمة:** تضمين الصورة أو حفظها منفصلة، وتضمين الترجمة (`ar` / `en`).
- **قائمة انتظار:** تنزيلات متوازية مع إيقاف مؤقت واستئناف، وعرض السرعة والوقت المتبقي.
- **إعدادات محفوظة:** حد السرعة، عدد التنزيلات المتوازية، تفضيل `H.264`، تنبيه عند الاكتمال.
- **تحديث `yt-dlp`** من داخل التطبيق.

**في Windows**
- **قائمة الانتظار تُحفظ** وتعود بعد إغلاق البرنامج؛ ما كان قيد التنزيل يظهر متوقفًا ويُستأنف بزر «بدء».
- **ملخص عند الانتهاء** (نجح / فشل)، وزر «بدء» يعيد المحاولة للفاشل.
- **سحب الروابط وإفلاتها** من المتصفح إلى النافذة، أو لصقها من الحافظة.
- **نقر مزدوج** على عنصر مكتمل لفتح مكان الملف، و**تنبيه** إن كان الرابط نُزّل سابقًا أو موجودًا في القائمة.
- **تثبيت أو تشغيل محمول**، وأيقونة في شريط المهام (System Tray)، ومراقب لسرعة الشبكة.
- **دقة عالية لكل شاشة** (Per-Monitor DPI).
- **أمان الأدوات:** تُنزَّل yt-dlp و ffmpeg و aria2 و Deno ويُتحقق من بصمتها (SHA-256) قبل الاستعمال، ويُثبَّت البرنامج في `%LOCALAPPDATA%\YtDlpApp`.
- **إشعار بالإصدارات الجديدة** عند تفعيل التحديث التلقائي (إشعار فقط، لا يُنزَّل شيء تلقائيًا).

---

## 💻 Windows

### التنزيل
من صفحة [Releases](../../releases) نزّل:
- `YtDlpPro-windows.exe`: النسخة الكاملة (الأدوات مضمّنة).
- `YtDlpPro-windows-lite.exe`: النسخة الخفيفة.
- `SHA256SUMS-windows.txt`: بصمات الملفات للتحقق منها.

### البناء من المصدر
المطلوب **MinGW-w64 (`g++`)** في `PATH`. من مجلد `windows`:

```bat
build.bat          :: نسخة كاملة (تنزّل الأدوات وتتحقق منها)
build.bat lite     :: نسخة خفيفة
```

أو يدويًا:

```bash
g++ -std=c++17 -O2 -municode -mwindows -static -o YtDlpPro.exe app.cpp \
    -lgdi32 -luser32 -lshell32 -lole32 -loleaut32 -luuid -ladvapi32 -liphlpapi -lbcrypt
```

### الاختبارات
المنطق المستقل عن Windows في `src/core.h`:

```bash
g++ -std=c++17 -Wall -o tests tests/test_core.cpp && ./tests
```

### مسار الحفظ الافتراضي
- الفيديو: `%USERPROFILE%\Downloads\YtDlpPro\Videos`
- الصوت: `%USERPROFILE%\Downloads\YtDlpPro\Music`

### بيانات البرنامج
تُحفظ في `%LOCALAPPDATA%\YtDlpApp`: الإعدادات `settings.ini`، والقائمة `queue.tsv`، والروابط المنزّلة `history.txt`، والأدوات في `bin`.

---

## 📱 Android

### البناء عبر GitHub Actions
1. ادخل إلى تبويب **Actions** في المستودع.
2. اختر **Build APK** ثم **Run workflow**.
3. بعد نجاح البناء نزّل **`YtDlpPro-APK`** من **Artifacts**، وثبّت `app-debug.apk`.

النسخ الموقّعة للنشر في [RELEASING.md](RELEASING.md).

### مسار الحفظ الافتراضي
- الفيديو: `Download/YtDlpPro/Videos`
- الصوت: `Download/YtDlpPro/Music`

---

## 🚀 الإصدارات

دفع وسم يبدأ بـ `v` (مثل `v2.4`) يشغّل `release.yml`: يبني حزم Android الموقّعة، ثم يضيف ملفات Windows إلى الإصدار نفسه. رقم الإصدار في Windows يؤخذ من الوسم. التفاصيل في [RELEASING.md](RELEASING.md).

---

## 📁 هيكل المستودع

```text
├── .github/workflows/
│   ├── build-apk.yml        # بناء تجريبي لـ Android (يدوي)
│   ├── build-windows.yml    # اختبارات وبناء Windows
│   └── release.yml          # نشر الإصدارات (Android + Windows)
├── windows/
│   ├── app.cpp              # نقطة التجميع: تضم ملفات src بالترتيب
│   ├── src/
│   │   ├── core.h           # منطق مستقل عن Windows (يغطيه tests/)
│   │   ├── version.h        # رقم الإصدار
│   │   ├── common.inc       # الألوان والبنى والمتغيرات العامة
│   │   ├── settings.inc     # المسارات والإعدادات
│   │   ├── process.inc      # تشغيل العمليات الخارجية وخيط التنزيل
│   │   ├── tools.inc        # تنزيل الأدوات وتحديثها
│   │   ├── draw.inc         # الرسم
│   │   ├── setup.inc        # التثبيت والإزالة
│   │   ├── queue.inc        # قائمة الانتظار والحفظ والسحب والإفلات
│   │   └── window.inc       # النافذة الرئيسية ونقطة الدخول
│   ├── tests/test_core.cpp
│   ├── uninstall.cpp        # أداة الإزالة
│   ├── verify.ps1           # التحقق من البصمات أثناء البناء
│   ├── build.bat
│   └── app.ico
├── app/                     # Android (Kotlin / Compose)
│   └── src/main/java/com/ytdlppro/app/
│       ├── MainActivity.kt, MainScreen.kt, AddTab.kt, QueueTab.kt
│       ├── ItemCard.kt, Dialogs.kt
│       ├── DownloadEngine.kt, DownloadService.kt, Prober.kt
│       ├── QueueStore.kt, SettingsStore.kt, StorageHelper.kt
│       └── Models.kt, Utils.kt, ...
├── build.gradle.kts / settings.gradle.kts / gradle.properties
├── RELEASING.md
└── README.md
```
