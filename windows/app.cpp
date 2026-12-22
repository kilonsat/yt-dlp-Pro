// =====================================================================
//  yt-dlp Pro v2  -  Win32 أصلي، ملف مصدر واحد
//
//  الترجمة:  شغّل build.bat   أو:
//  g++ -std=c++17 -O2 -municode -mwindows -static -o YtDlpPro.exe app.cpp
//      -lgdi32 -luser32 -lshell32 -lole32 -luuid -ladvapi32 -liphlpapi -lbcrypt
//
//  الميزات: شروط وأحكام | مثبّت بمكان اختياري | ثيم فاتح/داكن | نافذة قابلة لتغيير الحجم
//  قوائم تشغيل | مقتطف أو فيديو كامل | قائمة انتظار + تنزيل متوازٍ | تقسيم التنزيل (aria2c / -N)
//  صورة مصغّرة وكلمات/ترجمة | حد السرعة | مراقب سرعة الإنترنت | إعدادات
// =====================================================================
#define WIN32_LEAN_AND_MEAN
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#include <winsock2.h>
#include <windows.h>
#include <iphlpapi.h>
#include <ole2.h>
#include <shellapi.h>
#include <shlobj.h>
#include <olectl.h>
#include <bcrypt.h>
#include <algorithm>
#include <atomic>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <cwctype>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include "src/core.h"
#include "src/version.h"
// الترتيب مهم: كل ملف يعتمد على ما قبله
#include "src/common.inc"
#include "src/settings.inc"
#include "src/process.inc"
#include "src/tools.inc"
#include "src/draw.inc"
#include "src/setup.inc"
#include "src/queue.inc"
#include "src/window.inc"
