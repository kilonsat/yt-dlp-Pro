// =====================================================================
//  yt-dlp Pro v2  -  Win32 أصلي، ملف مصدر واحد
//
//  الترجمة:  شغّل build.bat   أو:
//  g++ -std=c++17 -O2 -municode -mwindows -static -o YtDlpPro.exe app.cpp
//      -lgdi32 -luser32 -lshell32 -lole32 -luuid -ladvapi32 -liphlpapi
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
#include <string>
#include <thread>
#include <vector>

// ------------------------- ألوان (تتغير مع الثيم) -------------------------
static const COLORREF NOCLR = 0xFFFFFFFF;
static COLORREF C_BG, C_PANEL, C_BORD, C_TEXT, C_MUTED, C_ACC, C_RED, C_GREEN, C_AMBER;
static HBRUSH g_brBg = nullptr, g_brPanel = nullptr;

static const wchar_t* kBuild = L"" __DATE__ " " __TIME__;
static const wchar_t* kYtUrl = L"https://github.com/yt-dlp/yt-dlp/releases/latest/download/yt-dlp.exe";
static const wchar_t* kFfUrl = L"https://www.gyan.dev/ffmpeg/builds/ffmpeg-release-essentials.zip";
static const wchar_t* kDenoUrl = L"https://github.com/denoland/deno/releases/latest/download/deno-x86_64-pc-windows-msvc.zip";
static const wchar_t* kAriaUrl =
    L"https://github.com/aria2/aria2/releases/download/release-1.37.0/aria2-1.37.0-win-64bit-build1.zip";
static const wchar_t* kUninstKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\YtDlpPro";
static const wchar_t* kRegKey = L"Software\\YtDlpPro";

enum {
    IDC_URL = 101, IDC_PASTE, IDC_ADD, IDC_MODE0, IDC_MODE1, IDC_SEL, IDC_RNG0, IDC_RNG1,
    IDC_PL, IDC_THUMB, IDC_SUBS, IDC_FROM, IDC_TO, IDC_DIR, IDC_BROWSE, IDC_LIST, IDC_GO,
    IDC_PAUSE, IDC_REMOVE, IDC_CLEAR, IDC_BAR, IDC_STATUS, IDC_LOG, IDC_SPEED, IDC_SET,
    IDC_UPD, IDC_INST, IDC_OPEN, IDC_COUNT, IDC_EMPTY, IDC_VER
};
#define WM_APP_LOG      (WM_APP + 1)
#define WM_APP_STATUS   (WM_APP + 2)
#define WM_APP_PROG     (WM_APP + 3)  // wp=id, lp=0..1000
#define WM_APP_TITLE    (WM_APP + 4)  // wp=id, lp=wstring*
#define WM_APP_INFO     (WM_APP + 5)  // wp=id, lp=wstring*
#define WM_APP_ITEMDONE (WM_APP + 6)  // wp=id, lp=exit code
#define WM_APP_DONE     (WM_APP + 7)  // lp: 1 صيانة، 2 أداة
#define WM_APP_VER      (WM_APP + 8)
#define WM_APP_ASKFF    (WM_APP + 9)
#define WM_APP_META     (WM_APP + 10) // lp = Meta*
#define WM_APP_ERR      (WM_APP + 11) // wp=id, lp=wstring* (آخر خطأ من yt-dlp)
#define WM_APP_ROW      (WM_APP + 13) // wp=id, lp: 1 إيقاف/تشغيل الصف، 2 حذف الصف
#define WM_TRAY         (WM_APP + 20)
#define WM_APP_SHOW     (WM_APP + 21)
#define WM_APP_QUIT     (WM_APP + 22)

// ------------------------- بنى البيانات -------------------------
enum State { ST_WAIT, ST_RUN, ST_DONE, ST_FAIL, ST_PAUSED };
typedef std::shared_ptr<std::atomic<HANDLE>> JobHolder;

struct Item {
    int id = 0;
    std::wstring url, title, tag, info, from, to;
    int mode = 0, q = 0, prog = 0, stop = 0;  // mode: 0 فيديو، 1 موسيقى | stop: 1 إيقاف مؤقت، 2 حذف
    bool pl = false, clip = false, thumb = false, subs = false;
    State st = ST_WAIT;
    JobHolder job;
    std::shared_ptr<void> pic;  // الصورة المصغّرة (HBITMAP)
    int meta = 0;               // 0 لم يبدأ، 1 جارٍ، 2 تم، 3 فشل
    std::wstring err;           // سبب الفشل (مختصر)
    bool hold = false;          // أُوقف يدويًا: لا يبدأ تلقائيًا مع القائمة
};
struct Job {
    int id;
    std::wstring url, base, from, to;
    int mode, q, limit, conn, codec;
    bool pl, clip, thumb, subs, saveThumb, useAria;
    std::wstring extra;  // خيارات إضافية (كوكيز...)
    JobHolder job;
};

static const wchar_t* kVQ[4] = {L"الأفضل", L"1080p", L"720p", L"480p"};
static const wchar_t* kAQ[3] = {L"MP3", L"M4A", L"FLAC"};
static const wchar_t* kLimitTxt[7] = {L"غير محدود", L"256 KB/s", L"512 KB/s", L"1 MB/s", L"2 MB/s", L"5 MB/s", L"10 MB/s"};
static const wchar_t* kLimitVal[7] = {L"", L"256K", L"512K", L"1M", L"2M", L"5M", L"10M"};
static const int kConnV[5] = {1, 2, 4, 8, 16};
static const int kParV[6] = {1, 2, 3, 4, 5, 6};

// ------------------------- حالة عامة -------------------------
static HWND hMain, hTitle, hSpeed, hSet, hUpd, hUrl, hPaste, hAdd, hMode[2], hSel, hRng[2], hPL, hThumb, hSubs,
    hFrom, hTo, hDir, hBrowse, hList, hEmpty, hCount, hGo, hPause, hRemove, hClear, hBar, hStatus, hLog, hInstBtn,
    hOpen, hVer;
static HWND hLblUrl, hLblType, hLblQ, hLblRange, hLblFrom, hLblTo, hLblHint, hLblFolder, hLblQueue;
static HFONT g_fUI, g_fSmall, g_fTitle, g_fMono;
static HICON g_hIcon = nullptr;
static int g_dpi = 96;

static std::vector<Item> g_q;
static int g_nextId = 1;

// إعدادات
static int g_theme = 0, g_limit = 0, g_conn = 2, g_par = 2, g_codec = 0, g_cookies = 0;
static int g_mode = 0, g_vq = 0, g_aq = 0;
static bool g_pl = false, g_thumb = true, g_subs = false, g_clip = false;
static bool g_auto = true, g_saveThumb = false, g_beep = true;

static bool g_askedFf = false, g_active = false, g_maint = false, g_regInstalled = false;
static bool g_bg = true, g_trayOn = false, g_quitting = false;
static std::vector<int> g_pendingTools;
static int g_metaRunning = 0;
static std::wstring g_exePath, g_exeDir, g_appDir, g_binDir, g_ini;

static int S(int v) { return MulDiv(v, g_dpi, 96); }

// ------------------------- مساعدات عامة -------------------------
static std::wstring GetText(HWND h) {
    int n = GetWindowTextLengthW(h);
    std::wstring s(n + 1, L'\0');
    GetWindowTextW(h, &s[0], n + 1);
    s.resize(n);
    return s;
}
static std::wstring Trim(const std::wstring& s) {
    size_t a = s.find_first_not_of(L" \t\r\n");
    if (a == std::wstring::npos) return L"";
    size_t b = s.find_last_not_of(L" \t\r\n");
    return s.substr(a, b - a + 1);
}
static std::wstring Utf8ToW(const std::string& s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &w[0], n);
    return w;
}
static std::wstring Lower(std::wstring s) {
    for (auto& c : s) c = (wchar_t)towlower(c);
    return s;
}
static bool FileExists(const std::wstring& p) {
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}
static bool DirExists(const std::wstring& p) {
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}
static void MakeDirs(const std::wstring& p) { SHCreateDirectoryExW(nullptr, p.c_str(), nullptr); }
static std::wstring BinPath(const wchar_t* n) { return g_binDir + L"\\" + n; }
static std::wstring SpecialDir(int csidl) {
    wchar_t p[MAX_PATH] = L"";
    SHGetFolderPathW(nullptr, csidl, nullptr, 0, p);
    return p;
}

static void PostStr(HWND h, UINT msg, WPARAM wp, const std::wstring& s) {
    PostMessageW(h, msg, wp, (LPARAM) new std::wstring(s));
}
static void LogW(const std::wstring& l) { PostStr(hMain, WM_APP_LOG, 0, l); }
static void LogLine(const std::string& l) { if (!l.empty()) LogW(Utf8ToW(l)); }

static void AppendLog(const std::wstring& line) {
    if (!hLog) return;
    int len = GetWindowTextLengthW(hLog);
    if (len > 150000) {
        SendMessageW(hLog, EM_SETSEL, 0, 80000);
        SendMessageW(hLog, EM_REPLACESEL, FALSE, (LPARAM)L"");
        len = GetWindowTextLengthW(hLog);
    }
    SendMessageW(hLog, EM_SETSEL, len, len);
    std::wstring t = line + L"\r\n";
    SendMessageW(hLog, EM_REPLACESEL, FALSE, (LPARAM)t.c_str());
}
static void SetStatus(const std::wstring& s) { if (hStatus) SetWindowTextW(hStatus, s.c_str()); }

// ------------------------- الثيم -------------------------
static void ApplyTheme() {
    if (g_theme == 0) {
        C_BG = RGB(17, 19, 24); C_PANEL = RGB(28, 31, 39); C_BORD = RGB(46, 51, 63);
        C_TEXT = RGB(232, 234, 240); C_MUTED = RGB(135, 144, 163);
    } else {
        C_BG = RGB(240, 243, 248); C_PANEL = RGB(255, 255, 255); C_BORD = RGB(210, 216, 228);
        C_TEXT = RGB(24, 28, 38); C_MUTED = RGB(96, 106, 126);
    }
    C_ACC = RGB(59, 130, 246); C_RED = RGB(239, 68, 68); C_GREEN = RGB(34, 197, 94); C_AMBER = RGB(245, 158, 11);
    if (g_brBg) DeleteObject(g_brBg);
    if (g_brPanel) DeleteObject(g_brPanel);
    g_brBg = CreateSolidBrush(C_BG);
    g_brPanel = CreateSolidBrush(C_PANEL);
}

static void ApplyTitleBar(HWND w) {
    static HMODULE dwm = LoadLibraryW(L"dwmapi.dll");
    if (!dwm) return;
    typedef HRESULT(WINAPI * DwmSetFn)(HWND, DWORD, LPCVOID, DWORD);
    DwmSetFn fn = (DwmSetFn)(void*)GetProcAddress(dwm, "DwmSetWindowAttribute");
    if (fn) {
        BOOL on = (g_theme == 0);
        fn(w, 20, &on, sizeof(on));
        fn(w, 19, &on, sizeof(on));
        SetWindowPos(w, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    }
}

// ------------------------- المسارات والإعدادات -------------------------
static bool ReadRegInstallDir(std::wstring& out) {
    HKEY k;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kRegKey, 0, KEY_READ, &k) != ERROR_SUCCESS) return false;
    wchar_t b[MAX_PATH] = L"";
    DWORD sz = sizeof(b) - sizeof(wchar_t), t = 0;
    bool ok = RegQueryValueExW(k, L"InstallDir", nullptr, &t, (BYTE*)b, &sz) == ERROR_SUCCESS && t == REG_SZ;
    RegCloseKey(k);
    if (ok) out = b;
    return ok;
}
static void SetReg(HKEY k, const wchar_t* name, const std::wstring& v) {
    RegSetValueExW(k, name, 0, REG_SZ, (const BYTE*)v.c_str(), (DWORD)((v.size() + 1) * sizeof(wchar_t)));
}

static void InitPaths() {
    wchar_t p[MAX_PATH];
    GetModuleFileNameW(nullptr, p, MAX_PATH);
    g_exePath = p;
    g_exeDir = g_exePath.substr(0, g_exePath.find_last_of(L'\\'));

    std::wstring reg;
    if (ReadRegInstallDir(reg) && DirExists(reg)) {
        g_appDir = reg;
        g_regInstalled = true;
    } else {
        wchar_t sd[32] = L"C:";
        GetEnvironmentVariableW(L"SystemDrive", sd, 32);
        g_appDir = std::wstring(sd) + L"\\YtDlpApp";
    }
    MakeDirs(g_appDir + L"\\bin");
    if (!DirExists(g_appDir + L"\\bin")) {
        g_appDir = SpecialDir(CSIDL_LOCAL_APPDATA) + L"\\YtDlpApp";
        MakeDirs(g_appDir + L"\\bin");
    }
    g_binDir = g_appDir + L"\\bin";
    g_ini = g_appDir + L"\\settings.ini";
}
static bool IsInstalled() { return Lower(g_exeDir) == Lower(g_appDir); }

static void LoadSettings() {
    auto I = [&](const wchar_t* k, int d) { return (int)GetPrivateProfileIntW(L"app", k, d, g_ini.c_str()); };
    g_theme = std::clamp(I(L"theme", 0), 0, 1);
    g_limit = std::clamp(I(L"limit", 0), 0, 6);
    g_conn = std::clamp(I(L"conn", 2), 0, 4);
    g_par = std::clamp(I(L"par", 2), 0, 5);
    if (I(L"ver", 0) < 3) g_par = 2;  // الإصدار الجديد: 3 تنزيلات متوازية افتراضيًا
    g_cookies = std::clamp(I(L"cookies", 0), 0, 4);
    g_codec = std::clamp(I(L"codec", 0), 0, 1);
    g_mode = std::clamp(I(L"mode", 0), 0, 1);
    g_vq = std::clamp(I(L"vq", 0), 0, 3);
    g_aq = std::clamp(I(L"aq", 0), 0, 2);
    g_pl = I(L"pl", 0) != 0;
    g_thumb = I(L"thumb", 1) != 0;
    g_subs = I(L"subs", 0) != 0;
    g_auto = I(L"auto", 1) != 0;
    g_saveThumb = I(L"savethumb", 0) != 0;
    g_beep = I(L"beep", 1) != 0;
    g_bg = I(L"bg", 1) != 0;
}
static void SaveSettings() {
    auto W = [](const wchar_t* k, const std::wstring& v) { WritePrivateProfileStringW(L"app", k, v.c_str(), g_ini.c_str()); };
    auto N = [&](const wchar_t* k, int v) { W(k, std::to_wstring(v)); };
    if (hDir) W(L"dir", GetText(hDir));
    N(L"theme", g_theme); N(L"limit", g_limit); N(L"conn", g_conn); N(L"par", g_par); N(L"codec", g_codec);
    N(L"mode", g_mode); N(L"vq", g_vq); N(L"aq", g_aq); N(L"pl", g_pl); N(L"thumb", g_thumb); N(L"subs", g_subs);
    N(L"auto", g_auto); N(L"savethumb", g_saveThumb); N(L"beep", g_beep); N(L"bg", g_bg); N(L"cookies", g_cookies); N(L"ver", 3);
}

// ------------------------- الأيقونة (تُرسم برمجيًا) -------------------------
static std::vector<BYTE> BuildIconDib(int N) {
    std::vector<uint32_t> px((size_t)N * N, 0);
    auto inSq = [](double u, double v) {
        double qx = std::fabs(u - 0.5) - (0.46 - 0.20), qy = std::fabs(v - 0.5) - (0.46 - 0.20);
        double d = std::hypot(std::max(qx, 0.0), std::max(qy, 0.0)) + std::min(std::max(qx, qy), 0.0) - 0.20;
        return d < 0;
    };
    auto inArrow = [](double u, double v) {
        if (u >= 0.43 && u <= 0.57 && v >= 0.18 && v <= 0.50) return true;
        if (u >= 0.30 && u <= 0.70 && v >= 0.77 && v <= 0.83) return true;
        // مثلث الرأس (0.27,0.46) (0.73,0.46) (0.5,0.72)
        if (v >= 0.46 && v <= 0.72) {
            double t = (v - 0.46) / 0.26;
            double half = 0.23 * (1.0 - t);
            return std::fabs(u - 0.5) <= half;
        }
        return false;
    };
    for (int y = 0; y < N; y++) {
        for (int x = 0; x < N; x++) {
            int cnt = 0;
            double r = 0, g = 0, b = 0;
            for (int sy = 0; sy < 4; sy++) {
                for (int sx = 0; sx < 4; sx++) {
                    double u = (x + (sx + 0.5) / 4) / N, v = (y + (sy + 0.5) / 4) / N;
                    if (!inSq(u, v)) continue;
                    cnt++;
                    if (inArrow(u, v)) { r += 255; g += 255; b += 255; }
                    else { r += 96 + (30 - 96) * v; g += 165 + (64 - 165) * v; b += 250 + (175 - 250) * v; }
                }
            }
            if (cnt) {
                uint32_t a = (uint32_t)(255.0 * cnt / 16.0);
                uint32_t R = (uint32_t)(r / cnt), G = (uint32_t)(g / cnt), B = (uint32_t)(b / cnt);
                px[(size_t)y * N + x] = (a << 24) | (R << 16) | (G << 8) | B;
            }
        }
    }
    BITMAPINFOHEADER bh{};
    bh.biSize = sizeof(bh);
    bh.biWidth = N;
    bh.biHeight = N * 2;
    bh.biPlanes = 1;
    bh.biBitCount = 32;
    bh.biSizeImage = N * N * 4 + N * ((N + 31) / 32) * 4;
    std::vector<BYTE> out(sizeof(bh) + bh.biSizeImage, 0);
    memcpy(out.data(), &bh, sizeof(bh));
    BYTE* p = out.data() + sizeof(bh);
    for (int y = 0; y < N; y++)  // من الأسفل للأعلى
        memcpy(p + (size_t)(N - 1 - y) * N * 4, &px[(size_t)y * N], (size_t)N * 4);
    return out;
}

static HICON MakeAppIcon() {
    HICON ic = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1));
    if (ic) return ic;
    auto dib = BuildIconDib(64);
    return CreateIconFromResourceEx(dib.data(), (DWORD)dib.size(), TRUE, 0x00030000, 64, 64, LR_DEFAULTCOLOR);
}

static bool WriteIcoFile(const std::wstring& path) {
    auto dib = BuildIconDib(64);
    BYTE hdr[22] = {0, 0, 1, 0, 1, 0};
    hdr[6] = 64; hdr[7] = 64; hdr[8] = 0; hdr[9] = 0;
    hdr[10] = 1; hdr[11] = 0; hdr[12] = 32; hdr[13] = 0;
    DWORD sz = (DWORD)dib.size(), off = 22;
    memcpy(hdr + 14, &sz, 4);
    memcpy(hdr + 18, &off, 4);
    HANDLE f = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    DWORD w = 0;
    WriteFile(f, hdr, 22, &w, nullptr);
    WriteFile(f, dib.data(), (DWORD)dib.size(), &w, nullptr);
    CloseHandle(f);
    return true;
}

// ------------------------- الموارد المدمجة -------------------------
struct Emb { int id; const wchar_t* name; };
static const Emb kEmb[] = {{101, L"yt-dlp.exe"}, {102, L"ffmpeg.exe"}, {103, L"ffprobe.exe"}, {104, L"aria2c.exe"}};
#ifndef SZ_101
#define SZ_101 0u
#endif
#ifndef SZ_102
#define SZ_102 0u
#endif
#ifndef SZ_103
#define SZ_103 0u
#endif
#ifndef SZ_104
#define SZ_104 0u
#endif
#ifndef SZ_105
#define SZ_105 0u
#endif
// الحجم الأصلي الدقيق (يمرّره build.bat) — بدونه قد يُستخرج الملف بحشو زائد ويتلف yt-dlp
static DWORD ExactSize(int id) {
    switch (id) {
        case 101: return SZ_101;
        case 102: return SZ_102;
        case 103: return SZ_103;
        case 104: return SZ_104;
        case 105: return SZ_105;
    }
    return 0;
}

static bool HasRes(int id) { return FindResourceW(nullptr, MAKEINTRESOURCEW(id), RT_RCDATA) != nullptr; }

static bool ExtractRes(int id, const std::wstring& dst) {
    HRSRC r = FindResourceW(nullptr, MAKEINTRESOURCEW(id), RT_RCDATA);
    if (!r) return false;
    HGLOBAL g = LoadResource(nullptr, r);
    DWORD sz = SizeofResource(nullptr, r);
    DWORD exact = ExactSize(id);
    if (exact > 0 && exact <= sz) sz = exact;
    const char* p = (const char*)LockResource(g);
    if (!p || !sz) return false;
    std::wstring tmp = dst + L".tmp";
    HANDLE f = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    DWORD off = 0;
    bool ok = true;
    while (off < sz) {
        DWORD n = std::min<DWORD>(1 << 20, sz - off), w = 0;
        if (!WriteFile(f, p + off, n, &w, nullptr) || w == 0) { ok = false; break; }
        off += w;
    }
    CloseHandle(f);
    if (!ok) { DeleteFileW(tmp.c_str()); return false; }
    return MoveFileExW(tmp.c_str(), dst.c_str(), MOVEFILE_REPLACE_EXISTING) != 0;
}

// ------------------------- تشغيل عملية خارجية -------------------------
static DWORD RunProcess(const std::wstring& cmdIn, const std::function<void(const std::string&)>& onLine,
                        const JobHolder& holder) {
    SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
    HANDLE rd = nullptr, wr = nullptr;
    if (!CreatePipe(&rd, &wr, &sa, 0)) return (DWORD)-1;
    SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdOutput = wr;
    si.hStdError = wr;
    si.hStdInput = INVALID_HANDLE_VALUE;
    PROCESS_INFORMATION pi{};

    std::vector<wchar_t> buf(cmdIn.begin(), cmdIn.end());
    buf.push_back(L'\0');
    DWORD flags = CREATE_NO_WINDOW | (holder ? CREATE_SUSPENDED : 0);
    BOOL ok = CreateProcessW(nullptr, buf.data(), nullptr, nullptr, TRUE, flags, nullptr, nullptr, &si, &pi);
    CloseHandle(wr);
    if (!ok) { CloseHandle(rd); return (DWORD)-1; }

    HANDLE job = nullptr;
    if (holder) {
        job = CreateJobObjectW(nullptr, nullptr);
        if (job) {
            JOBOBJECT_EXTENDED_LIMIT_INFORMATION info{};
            info.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
            SetInformationJobObject(job, JobObjectExtendedLimitInformation, &info, sizeof(info));
            AssignProcessToJobObject(job, pi.hProcess);
            holder->store(job);
        }
        ResumeThread(pi.hThread);
    }

    char chunk[4096];
    std::string line;
    DWORD got = 0;
    while (ReadFile(rd, chunk, sizeof(chunk), &got, nullptr) && got > 0) {
        for (DWORD i = 0; i < got; i++) {
            if (chunk[i] == '\n' || chunk[i] == '\r') { if (!line.empty()) onLine(line); line.clear(); }
            else line.push_back(chunk[i]);
        }
    }
    if (!line.empty()) onLine(line);

    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    CloseHandle(rd);
    if (holder) { holder->store(nullptr); if (job) CloseHandle(job); }
    return code;
}

static void KillJob(const JobHolder& h) {
    if (!h) return;
    HANDLE j = h->load();
    if (j) TerminateJobObject(j, 1);
}

// yt-dlp يحتاج محرك جافاسكربت (Deno) لتنزيل يوتيوب بكامل الجودات
static std::wstring JsRuntimeArg() {
    std::wstring d = BinPath(L"deno.exe");
    return FileExists(d) ? (L" --js-runtimes \"deno:" + d + L"\"") : std::wstring();
}

static std::wstring FriendlyError(const std::string& e) {
    std::string l = e;
    for (auto& c : l) c = (char)tolower((unsigned char)c);
    auto has = [&](const char* k) { return l.find(k) != std::string::npos; };
    size_t k = e.find("ERROR:");
    std::wstring raw = Trim(Utf8ToW(k == std::string::npos ? e : e.substr(k + 6)));
    if (raw.size() > 150) raw = raw.substr(0, 150) + L"…";
    if (has("pyinstaller") || has("pyi-")) return L"ملف yt-dlp تالف — أعد البناء بـ build.bat أو اضغط «تحديث»";
    if (has("javascript runtime") || has("challenge") || has("signature")) return L"يحتاج Deno (الإعدادات ← تنزيل Deno) — " + raw;
    if (has("could not copy") && (has("chrome") || has("edge") || has("brave")) || has("dpapi"))
        return L"Chrome/Edge يمنع قراءة الكوكيز — اختر Firefox أو ضع cookies.txt — " + raw;
    if (has("login required") || has("log in") || has("logged in") || has("empty media response") || has("registered users") ||
        has("cookies") || has("rate-limit"))
        return L"يتطلب تسجيل الدخول — اختر متصفحك في الإعدادات (Cookies) أو ضع cookies.txt — " + raw;
    if (has("sign in to confirm") || has("not a bot")) return L"يوتيوب يطلب التحقق — جرّب لاحقًا أو حدّث yt-dlp — " + raw;
    if (has("ffmpeg") && (has("not found") || has("not installed"))) return L"ffmpeg غير موجود — " + raw;
    if (has("http error 403")) return L"403 مرفوض: حدّث yt-dlp وثبّت Deno — " + raw;
    if (has("unavailable") || has("private video")) return L"الفيديو غير متاح — " + raw;
    if (has("unsupported url")) return L"رابط غير مدعوم — " + raw;
    return raw;
}

// ملفات الارتباط (لإنستجرام/فيسبوك وما يتطلب تسجيل دخول)
static std::wstring CookieArgs() {
    std::wstring f = g_appDir + L"\\cookies.txt";
    if (FileExists(f)) return L" --cookies \"" + f + L"\"";
    static const wchar_t* br[] = {L"", L"firefox", L"chrome", L"edge", L"brave"};
    if (g_cookies > 0 && g_cookies < 5) return std::wstring(L" --cookies-from-browser ") + br[g_cookies];
    return std::wstring();
}

static std::wstring YtCommand() {
    std::wstring local = BinPath(L"yt-dlp.exe");
    return FileExists(local) ? (L"\"" + local + L"\"") : L"yt-dlp.exe";
}

// ------------------------- خيط التحميل -------------------------
static std::string Collapse(const std::string& s) {
    std::string o;
    bool sp = false;
    for (char c : s) {
        if (c == ' ') { if (!sp) o += c; sp = true; }
        else { o += c; sp = false; }
    }
    return o;
}

static std::string TitleFromPath(std::string path) {
    size_t sl = path.find_last_of("\\/");
    if (sl != std::string::npos) path = path.substr(sl + 1);
    size_t dot = path.find_last_of('.');
    if (dot != std::string::npos && dot > 0) path = path.substr(0, dot);
    size_t f = path.rfind(".f");
    if (f != std::string::npos && f + 2 < path.size()) {
        bool ok = true;
        for (size_t i = f + 2; i < path.size(); i++)
            if (!(isdigit((unsigned char)path[i]) || path[i] == '-')) ok = false;
        if (ok) path = path.substr(0, f);
    }
    return path;
}

static bool ValidTime(const std::wstring& t) {
    if (t.empty()) return true;
    for (wchar_t c : t) if (!(iswdigit(c) || c == L':' || c == L'.')) return false;
    return true;
}

static void Worker(Job j) {
    std::wstring outDir = j.base;
    while (!outDir.empty() && outDir.back() == L'\\') outDir.pop_back();
    outDir += (j.mode == 0 ? L"\\Videos" : L"\\Music");
    MakeDirs(outDir);

    std::wstring cmd = YtCommand() + L" --newline --encoding utf-8 --ignore-errors --embed-metadata --retries 10 --fragment-retries 10 --socket-timeout 30 --trim-filenames 120" + JsRuntimeArg() + j.extra;
    if (FileExists(BinPath(L"ffmpeg.exe"))) cmd += L" --ffmpeg-location \"" + g_binDir + L"\"";
    cmd += j.pl ? L" --yes-playlist" : L" --no-playlist";

    if (j.limit > 0) cmd += std::wstring(L" --limit-rate ") + kLimitVal[j.limit];
    int conn = kConnV[j.conn];
    if (j.useAria) {
        cmd += L" --downloader \"http,https:" + BinPath(L"aria2c.exe") + L"\" --downloader-args \"aria2c:-x " +
               std::to_wstring(conn) + L" -s " + std::to_wstring(conn) + L" -k 1M\"";
    } else if (conn > 1) {
        cmd += L" -N " + std::to_wstring(conn);
    }

    if (j.mode == 0) {
        switch (j.q) {
            case 1: cmd += L" -f \"bv*[height<=1080]+ba/b[height<=1080]/bv*+ba/b\""; break;
            case 2: cmd += L" -f \"bv*[height<=720]+ba/b[height<=720]/bv*+ba/b\""; break;
            case 3: cmd += L" -f \"bv*[height<=480]+ba/b[height<=480]/bv*+ba/b\""; break;
            default: cmd += L" -f \"bv*+ba/b\""; break;
        }
        if (j.codec == 1) cmd += L" -S \"vcodec:h264,res,acodec:m4a\"";
        cmd += L" --merge-output-format mp4";
        if (j.subs) cmd += L" --write-subs --write-auto-subs --sub-langs \"ar.*,en.*\" --embed-subs";
    } else {
        const wchar_t* fmts[] = {L"mp3", L"m4a", L"flac"};
        cmd += L" -f \"ba/b\" -x --audio-format " + std::wstring(fmts[j.q < 3 ? j.q : 0]) + L" --audio-quality 0";
        if (j.subs) cmd += L" --write-subs --sub-langs \"ar.*,en.*\" --convert-subs lrc";
    }
    if (j.thumb) cmd += L" --embed-thumbnail";
    if (j.saveThumb) cmd += L" --write-thumbnail";
    if (j.thumb || j.saveThumb) cmd += L" --convert-thumbnails jpg";

    bool clip = j.clip && !j.pl;
    if (clip) {
        std::wstring from = j.from.empty() ? L"0" : j.from;
        std::wstring to = j.to.empty() ? L"inf" : j.to;
        cmd += L" --download-sections \"*" + from + L"-" + to + L"\" --force-keyframes-at-cuts";
    }
    cmd += L" -P \"" + outDir + L"\" -o \"%(playlist_title&{}/|)s%(playlist_index&{} - |)s%(title)s" +
           (clip ? L" [clip]" : L"") + L".%(ext)s\"";
    cmd += L" -- \"" + j.url + L"\"";

    int curIdx = 1, total = 1;
    std::wstring prefix;
    std::string lastErr;
    auto onLine = [&](const std::string& s) {
        if (s.rfind("ERROR:", 0) == 0 || s.find("PYI-") != std::string::npos) lastErr = s;
        int a = 0, b = 0;
        float p = 0;
        if (sscanf(s.c_str(), "[download] Downloading item %d of %d", &a, &b) == 2) {
            curIdx = a;
            total = b > 0 ? b : 1;
            prefix = L"(" + std::to_wstring(a) + L"/" + std::to_wstring(b) + L")  ";
            PostStr(hMain, WM_APP_INFO, j.id, prefix);
            return;
        }
        if (s.rfind("[download] Downloading playlist: ", 0) == 0) {
            PostStr(hMain, WM_APP_TITLE, j.id, L"قائمة: " + Utf8ToW(s.substr(33)));
            LogLine(s);
            return;
        }
        if (sscanf(s.c_str(), "[download] %f%%", &p) == 1) {
            int overall = ((curIdx - 1) * 1000 + (int)(p * 10)) / total;
            PostMessageW(hMain, WM_APP_PROG, j.id, overall);
            PostStr(hMain, WM_APP_INFO, j.id, prefix + Utf8ToW(Collapse(s.substr(11))));
            return;
        }
        if (s.size() > 3 && s[0] == '[' && s[1] == '#') {  // مخرجات aria2c
            size_t pp = s.find("%)");
            size_t lp = (pp == std::string::npos) ? std::string::npos : s.rfind('(', pp);
            if (pp != std::string::npos && lp != std::string::npos) {
                int pct = atoi(s.c_str() + lp + 1);
                std::string info = std::to_string(pct) + "%";
                size_t d = s.find("DL:");
                if (d != std::string::npos) info += "  " + s.substr(d, s.find_first_of(" ]", d) - d);
                size_t e = s.find("ETA:");
                if (e != std::string::npos) info += "  " + s.substr(e, s.find_first_of(" ]", e) - e);
                PostMessageW(hMain, WM_APP_PROG, j.id, ((curIdx - 1) * 1000 + pct * 10) / total);
                PostStr(hMain, WM_APP_INFO, j.id, prefix + Utf8ToW(info));
                return;
            }
        }
        const char* d = strstr(s.c_str(), "Destination: ");
        if (d && s[0] == '[' && !j.pl) PostStr(hMain, WM_APP_TITLE, j.id, Utf8ToW(TitleFromPath(d + 13)));
        LogLine(s);
    };

    DWORD rc = RunProcess(cmd, onLine, j.job);
    if (rc == (DWORD)-1) LogW(L"تعذر تشغيل yt-dlp.exe.");
    else if (rc != 0 && !lastErr.empty()) PostStr(hMain, WM_APP_ERR, j.id, FriendlyError(lastErr));
    PostMessageW(hMain, WM_APP_ITEMDONE, j.id, (LPARAM)rc);
}

// ------------------------- خيوط الصيانة والأدوات -------------------------
static void Maintain(bool update) {
    wchar_t b[64] = L"";
    GetPrivateProfileStringW(L"app", L"build", L"", b, 64, g_ini.c_str());
    bool newBuild = wcscmp(b, kBuild) != 0;
    bool anyRes = false;
    for (const auto& e : kEmb) {
        if (!HasRes(e.id)) continue;
        anyRes = true;
        std::wstring dst = BinPath(e.name);
        if (!FileExists(dst) || newBuild) {
            PostStr(hMain, WM_APP_STATUS, 0, std::wstring(L"جاري تجهيز ") + e.name + L" ...");
            if (ExtractRes(e.id, dst)) LogW(std::wstring(L"تم تجهيز ") + e.name);
            else LogW(std::wstring(L"تعذر تجهيز ") + e.name);
        }
    }
    if (anyRes) WritePrivateProfileStringW(L"app", L"build", kBuild, g_ini.c_str());

    std::wstring yt = BinPath(L"yt-dlp.exe");
    bool have = FileExists(yt);
    if (!have) {
        PostStr(hMain, WM_APP_STATUS, 0, L"جاري تنزيل yt-dlp (أول تشغيل)...");
        LogW(L"تنزيل yt-dlp.exe من GitHub ...");
        std::wstring tmp = yt + L".tmp";
        DWORD rc = RunProcess(L"curl.exe -L --fail --silent --show-error -o \"" + tmp + L"\" " + kYtUrl, LogLine, nullptr);
        if (rc == 0 && MoveFileExW(tmp.c_str(), yt.c_str(), MOVEFILE_REPLACE_EXISTING)) {
            have = true;
            LogW(L"تم تنزيل yt-dlp.exe بنجاح.");
        } else {
            DeleteFileW(tmp.c_str());
            LogW(L"فشل تنزيل yt-dlp.exe — تحقق من الاتصال بالإنترنت.");
        }
    } else if (update) {
        PostStr(hMain, WM_APP_STATUS, 0, L"جاري البحث عن تحديث لـ yt-dlp...");
        RunProcess(L"\"" + yt + L"\" -U", LogLine, nullptr);
    }

    auto looksVer = [](const std::string& v) {
        return v.size() >= 6 && isdigit((unsigned char)v[0]) && v.find('.') != std::string::npos && v.find(' ') == std::string::npos;
    };
    std::string ver;
    auto getVer = [&]() {
        ver.clear();
        RunProcess(YtCommand() + L" --version", [&](const std::string& l) { if (ver.empty()) ver = l; }, nullptr);
    };
    getVer();
    if (have && !looksVer(ver)) {  // الملف تالف: نزّل نسخة سليمة تلقائيًا
        PostStr(hMain, WM_APP_STATUS, 0, L"ملف yt-dlp تالف — جاري تنزيل نسخة سليمة...");
        LogW(L"yt-dlp لا يعمل (" + Utf8ToW(ver) + L"). تنزيل نسخة جديدة ...");
        std::wstring tmp = yt + L".tmp";
        DWORD rc = RunProcess(L"curl.exe -L --fail --silent --show-error -o \"" + tmp + L"\" " + kYtUrl, LogLine, nullptr);
        if (rc == 0) {
            DeleteFileW(yt.c_str());
            if (MoveFileExW(tmp.c_str(), yt.c_str(), MOVEFILE_REPLACE_EXISTING)) { LogW(L"تم استبدال yt-dlp بنسخة سليمة."); getVer(); }
        } else {
            DeleteFileW(tmp.c_str());
            LogW(L"فشل تنزيل نسخة سليمة من yt-dlp.");
        }
    }
    PostStr(hMain, WM_APP_VER, 0, looksVer(ver) ? L"yt-dlp " + Utf8ToW(ver) : std::wstring(L"yt-dlp غير جاهز"));
    PostMessageW(hMain, WM_APP_DONE, 0, 1);

    bool ffMissing = !(FileExists(BinPath(L"ffmpeg.exe")) || SearchPathW(nullptr, L"ffmpeg.exe", nullptr, 0, nullptr, nullptr) > 0);
    bool jsMissing = !(FileExists(BinPath(L"deno.exe")) || SearchPathW(nullptr, L"deno.exe", nullptr, 0, nullptr, nullptr) > 0);
    if (have && (ffMissing || jsMissing)) PostMessageW(hMain, WM_APP_ASKFF, (ffMissing ? 1 : 0) | (jsMissing ? 2 : 0), 0);
}

static std::wstring FindSubFile(const std::wstring& tmp, const std::wstring& rel) {
    if (FileExists(tmp + L"\\" + rel)) return tmp + L"\\" + rel;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((tmp + L"\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return L"";
    std::wstring res;
    do {
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && fd.cFileName[0] != L'.') {
            std::wstring f = tmp + L"\\" + fd.cFileName + L"\\" + rel;
            if (FileExists(f)) { res = f; break; }
        }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return res;
}

// kind 0: ffmpeg | kind 1: aria2c
static void ToolWorker(int kind) {
    std::wstring name = kind == 0 ? L"ffmpeg" : (kind == 1 ? L"aria2c" : L"deno");
    std::wstring zip = g_appDir + L"\\" + name + L".zip";
    std::wstring tmp = g_appDir + L"\\" + name + L"_tmp";
    PostStr(hMain, WM_APP_STATUS, 0, L"جاري تنزيل " + name + L" ...");
    LogW(L"تنزيل " + name + L" ...");
    DWORD rc = RunProcess(L"curl.exe -L --fail --silent --show-error -o \"" + zip + L"\" " + (kind == 0 ? kFfUrl : (kind == 1 ? kAriaUrl : kDenoUrl)),
                          LogLine, nullptr);
    bool ok = false;
    if (rc == 0) {
        PostStr(hMain, WM_APP_STATUS, 0, L"جاري فك ضغط " + name + L" ...");
        MakeDirs(tmp);
        std::wstring rel = kind == 0 ? L"bin\\ffmpeg.exe" : (kind == 1 ? L"aria2c.exe" : L"deno.exe");
        std::wstring pat = kind == 0 ? L" \"*/bin/ffmpeg.exe\" \"*/bin/ffprobe.exe\"" : (kind == 1 ? L" \"*/aria2c.exe\"" : L" \"deno.exe\"");
        RunProcess(L"tar.exe -xf \"" + zip + L"\" -C \"" + tmp + L"\"" + pat, LogLine, nullptr);
        std::wstring f = FindSubFile(tmp, rel);
        if (f.empty()) {
            RunProcess(L"tar.exe -xf \"" + zip + L"\" -C \"" + tmp + L"\"", LogLine, nullptr);
            f = FindSubFile(tmp, rel);
        }
        if (!f.empty()) {
            std::wstring dir = f.substr(0, f.find_last_of(L'\\'));
            MoveFileExW(f.c_str(), BinPath((name + L".exe").c_str()).c_str(), MOVEFILE_REPLACE_EXISTING);
            if (kind == 0 && FileExists(dir + L"\\ffprobe.exe"))
                MoveFileExW((dir + L"\\ffprobe.exe").c_str(), BinPath(L"ffprobe.exe").c_str(), MOVEFILE_REPLACE_EXISTING);
            ok = true;
            LogW(L"تم تثبيت " + name + L" بنجاح.");
        } else {
            LogW(L"تعذر استخراج " + name + L".");
        }
    } else {
        LogW(L"فشل تنزيل " + name + L".");
    }
    DeleteFileW(zip.c_str());
    RunProcess(L"cmd.exe /c rmdir /s /q \"" + tmp + L"\"", LogLine, nullptr);
    PostMessageW(hMain, WM_APP_DONE, ok ? 0 : 1, 2);
}

// ------------------------- الرسم -------------------------
static COLORREF Blend(COLORREF a, COLORREF b, int pctB) {
    int r = GetRValue(a) + (GetRValue(b) - GetRValue(a)) * pctB / 100;
    int g = GetGValue(a) + (GetGValue(b) - GetGValue(a)) * pctB / 100;
    int bl = GetBValue(a) + (GetBValue(b) - GetBValue(a)) * pctB / 100;
    return RGB(r, g, bl);
}

static void RR(HDC dc, RECT r, int rad, COLORREF fill, COLORREF border) {
    HBRUSH b = CreateSolidBrush(fill);
    HPEN p = border == NOCLR ? (HPEN)GetStockObject(NULL_PEN) : CreatePen(PS_SOLID, 1, border);
    HGDIOBJ ob = SelectObject(dc, b), op = SelectObject(dc, p);
    RoundRect(dc, r.left, r.top, r.right + 1, r.bottom + 1, rad, rad);
    SelectObject(dc, ob);
    SelectObject(dc, op);
    DeleteObject(b);
    if (border != NOCLR) DeleteObject(p);
}

static void Ring(HDC dc, RECT r, int rad, COLORREF col) {
    HPEN p = CreatePen(PS_SOLID, 1, col);
    HGDIOBJ ob = SelectObject(dc, GetStockObject(NULL_BRUSH)), op = SelectObject(dc, p);
    RoundRect(dc, r.left, r.top, r.right + 1, r.bottom + 1, rad, rad);
    SelectObject(dc, ob);
    SelectObject(dc, op);
    DeleteObject(p);
}

static HWND g_hot = nullptr;

static void DrawBtn(const DRAWITEMSTRUCT* d, COLORREF bg, COLORREF fg, COLORREF border, COLORREF glow) {
    HDC dc = d->hDC;
    RECT r = d->rcItem;
    FillRect(dc, &r, g_brBg);
    bool disabled = (d->itemState & ODS_DISABLED) != 0;
    bool pressed = (d->itemState & ODS_SELECTED) != 0;
    bool hot = (d->hwndItem == g_hot) && !disabled;
    RECT body = r;
    InflateRect(&body, -S(4), -S(4));
    if (hot) {  // توهّج
        for (int k = 3; k >= 1; k--) {
            RECT g = body;
            InflateRect(&g, k * std::max(1, S(1)), k * std::max(1, S(1)));
            Ring(dc, g, S(10) + k * 2, Blend(C_BG, glow, (4 - k) * 16 + (pressed ? 0 : 8)));
        }
    }
    if (disabled) {
        bg = Blend(bg, C_BG, 60);
        fg = Blend(C_MUTED, C_BG, 45);
        if (border != NOCLR) border = Blend(border, C_BG, 50);
    } else if (pressed) {
        bg = Blend(bg, RGB(0, 0, 0), 22);
    } else if (hot) {
        bg = Blend(bg, glow, 14);
        if (border != NOCLR) border = Blend(border, glow, 55);
    }
    RR(dc, body, S(10), bg, border);
    wchar_t t[96];
    GetWindowTextW(d->hwndItem, t, 96);
    SelectObject(dc, g_fUI);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, fg);
    DrawTextW(dc, t, -1, &body, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
}

static void DrawCheck(const DRAWITEMSTRUCT* d, bool on) {
    HDC dc = d->hDC;
    RECT r = d->rcItem;
    FillRect(dc, &r, g_brBg);
    bool hot = (d->hwndItem == g_hot) && !(d->itemState & ODS_DISABLED);
    int bs = S(18);
    RECT b{r.left + S(2), (r.top + r.bottom - bs) / 2, r.left + S(2) + bs, (r.top + r.bottom + bs) / 2};
    if (hot) {
        RECT g = b;
        InflateRect(&g, S(3), S(3));
        Ring(dc, g, S(10), Blend(C_BG, C_ACC, 45));
    }
    RR(dc, b, S(6), on ? C_ACC : C_PANEL, on ? NOCLR : (hot ? C_ACC : C_BORD));
    if (on) {
        HPEN p = CreatePen(PS_SOLID, std::max(2, S(2)), RGB(255, 255, 255));
        HGDIOBJ op = SelectObject(dc, p);
        MoveToEx(dc, b.left + bs * 22 / 100, b.top + bs / 2, nullptr);
        LineTo(dc, b.left + bs * 43 / 100, b.top + bs * 70 / 100);
        LineTo(dc, b.left + bs * 78 / 100, b.top + bs * 30 / 100);
        SelectObject(dc, op);
        DeleteObject(p);
    }
    wchar_t t[160];
    GetWindowTextW(d->hwndItem, t, 160);
    RECT tr = r;
    tr.left = b.right + S(10);
    SelectObject(dc, g_fUI);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, C_TEXT);
    DrawTextW(dc, t, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
}

static void DrawSelect(const DRAWITEMSTRUCT* d) {
    HDC dc = d->hDC;
    RECT r = d->rcItem;
    FillRect(dc, &r, g_brBg);
    bool dis = (d->itemState & ODS_DISABLED) != 0;
    bool hot = (d->hwndItem == g_hot) && !dis;
    RECT body = r;
    InflateRect(&body, -S(3), -S(3));
    if (hot) {
        for (int k = 2; k >= 1; k--) {
            RECT g = body;
            InflateRect(&g, k * std::max(1, S(1)), k * std::max(1, S(1)));
            Ring(dc, g, S(10) + k * 2, Blend(C_BG, C_ACC, (3 - k) * 22));
        }
    }
    RR(dc, body, S(10), C_PANEL, hot ? C_ACC : C_BORD);
    wchar_t t[96];
    GetWindowTextW(d->hwndItem, t, 96);
    RECT tr = body;
    tr.left += S(14);
    tr.right -= S(34);
    SelectObject(dc, g_fUI);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, dis ? Blend(C_MUTED, C_BG, 45) : C_TEXT);
    DrawTextW(dc, t, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    int cx = body.right - S(18), cy = (body.top + body.bottom) / 2;
    HPEN p = CreatePen(PS_SOLID, std::max(2, S(2)), hot ? C_ACC : C_MUTED);
    HGDIOBJ op = SelectObject(dc, p);
    MoveToEx(dc, cx - S(5), cy - S(2), nullptr);
    LineTo(dc, cx, cy + S(3));
    LineTo(dc, cx + S(5), cy - S(3));
    SelectObject(dc, op);
    DeleteObject(p);
}

// قائمة اختيار مظلمة (Select Box)
struct MenuItemData { std::wstring text; bool checked; };
static int g_menuMinW = 0;

static int ShowSelectAt(HWND owner, int x, int y, int minW, const std::vector<std::wstring>& opts, int cur,
                        UINT flags = TPM_LEFTALIGN | TPM_TOPALIGN) {
    HMENU m = CreatePopupMenu();
    MENUINFO mi{};
    mi.cbSize = sizeof(mi);
    mi.fMask = MIM_BACKGROUND;
    mi.hbrBack = g_brPanel;
    SetMenuInfo(m, &mi);
    std::vector<MenuItemData> data(opts.size());
    for (size_t i = 0; i < opts.size(); i++) {
        data[i].text = opts[i];
        data[i].checked = ((int)i == cur);
        AppendMenuW(m, MF_OWNERDRAW, 1000 + i, (LPCWSTR)&data[i]);
    }
    g_menuMinW = minW;
    SetForegroundWindow(owner);
    int cmd = TrackPopupMenu(m, TPM_RETURNCMD | TPM_NONOTIFY | flags, x, y, 0, owner, nullptr);
    PostMessageW(owner, WM_NULL, 0, 0);
    DestroyMenu(m);
    return cmd >= 1000 ? cmd - 1000 : -1;
}

static int ShowSelect(HWND owner, HWND btn, const std::vector<std::wstring>& opts, int cur) {
    RECT rc;
    GetWindowRect(btn, &rc);
    return ShowSelectAt(owner, rc.left, rc.bottom + 2, rc.right - rc.left, opts, cur);
}

static bool MenuMeasure(MEASUREITEMSTRUCT* m) {
    if (m->CtlType != ODT_MENU) return false;
    auto* d = (MenuItemData*)m->itemData;
    HDC dc = GetDC(nullptr);
    HGDIOBJ of = SelectObject(dc, g_fUI);
    SIZE sz{0, 0};
    GetTextExtentPoint32W(dc, d->text.c_str(), (int)d->text.size(), &sz);
    SelectObject(dc, of);
    ReleaseDC(nullptr, dc);
    m->itemWidth = std::max<UINT>(std::max(0, g_menuMinW - S(26)), sz.cx + S(48));
    m->itemHeight = S(34);
    return true;
}

static bool MenuDraw(DRAWITEMSTRUCT* d) {
    if (d->CtlType != ODT_MENU) return false;
    auto* it = (MenuItemData*)d->itemData;
    HDC dc = d->hDC;
    RECT r = d->rcItem;
    FillRect(dc, &r, g_brPanel);
    bool hot = (d->itemState & ODS_SELECTED) != 0;
    RECT c = r;
    InflateRect(&c, -S(4), -S(2));
    if (hot) RR(dc, c, S(8), Blend(C_PANEL, C_ACC, 30), NOCLR);
    RECT tr = c;
    tr.left += S(12);
    tr.right -= S(30);
    SelectObject(dc, g_fUI);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, it->checked ? C_ACC : C_TEXT);
    DrawTextW(dc, it->text.c_str(), -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    if (it->checked) {
        int cx = c.right - S(18), cy = (c.top + c.bottom) / 2;
        HPEN p = CreatePen(PS_SOLID, std::max(2, S(2)), C_ACC);
        HGDIOBJ op = SelectObject(dc, p);
        MoveToEx(dc, cx - S(5), cy, nullptr);
        LineTo(dc, cx - S(1), cy + S(4));
        LineTo(dc, cx + S(6), cy - S(4));
        SelectObject(dc, op);
        DeleteObject(p);
    }
    return true;
}

// تفاعل الأزرار: توهّج عند المرور + مؤشر اليد
static WNDPROC g_oldBtn = nullptr;
static LRESULT CALLBACK BtnProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_MOUSEMOVE && g_hot != h) {
        HWND old = g_hot;
        g_hot = h;
        if (old) InvalidateRect(old, nullptr, FALSE);
        TRACKMOUSEEVENT t{sizeof(t), TME_LEAVE, h, 0};
        TrackMouseEvent(&t);
        InvalidateRect(h, nullptr, FALSE);
    } else if (m == WM_MOUSELEAVE) {
        if (g_hot == h) g_hot = nullptr;
        InvalidateRect(h, nullptr, FALSE);
    } else if (m == WM_SETCURSOR && IsWindowEnabled(h)) {
        SetCursor(LoadCursorW(nullptr, IDC_HAND));
        return TRUE;
    }
    return CallWindowProcW(g_oldBtn, h, m, w, l);
}

static HWND MkP(HWND parent, const wchar_t* cls, const wchar_t* text, DWORD style, int x, int y, int w, int h, int id,
                HFONT font) {
    HWND c = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | style, S(x), S(y), S(w), S(h), parent,
                             (HMENU)(INT_PTR)id, GetModuleHandleW(nullptr), nullptr);
    SendMessageW(c, WM_SETFONT, (WPARAM)font, TRUE);
    if (wcscmp(cls, L"BUTTON") == 0 && (style & 0xF) == BS_OWNERDRAW) {
        WNDPROC o = (WNDPROC)SetWindowLongPtrW(c, GWLP_WNDPROC, (LONG_PTR)BtnProc);
        if (!g_oldBtn) g_oldBtn = o;
    }
    return c;
}
static HWND Mk(const wchar_t* cls, const wchar_t* text, DWORD style, int x, int y, int w, int h, int id, HFONT font) {
    return MkP(hMain, cls, text, style, x, y, w, h, id, font);
}

// ------------------------- التثبيت / الإزالة -------------------------
static bool MakeLink(const std::wstring& lnk, const std::wstring& target, const std::wstring& icon,
                     const std::wstring& workDir) {
    IShellLinkW* sl = nullptr;
    if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW, (void**)&sl))) return false;
    sl->SetPath(target.c_str());
    sl->SetWorkingDirectory(workDir.c_str());
    sl->SetDescription(L"yt-dlp Pro");
    sl->SetIconLocation(icon.c_str(), 0);
    IPersistFile* pf = nullptr;
    bool ok = false;
    if (SUCCEEDED(sl->QueryInterface(IID_IPersistFile, (void**)&pf))) {
        ok = SUCCEEDED(pf->Save(lnk.c_str(), TRUE));
        pf->Release();
    }
    sl->Release();
    return ok;
}

static bool DoInstall(std::wstring dir, bool desk, bool menu) {
    while (!dir.empty() && dir.back() == L'\\') dir.pop_back();
    if (dir.empty() || dir.find(L'"') != std::wstring::npos) {
        MessageBoxW(nullptr, L"مسار التثبيت غير صالح.", L"التثبيت", MB_OK | MB_ICONERROR);
        return false;
    }
    MakeDirs(dir + L"\\bin");
    std::wstring dst = dir + L"\\YtDlpPro.exe";
    if (Lower(dst) != Lower(g_exePath) && !CopyFileW(g_exePath.c_str(), dst.c_str(), FALSE)) {
        MessageBoxW(nullptr, L"تعذر نسخ البرنامج إلى مجلد التثبيت. اختر مجلدًا آخر.", L"التثبيت", MB_OK | MB_ICONERROR);
        return false;
    }
    std::wstring ico = dir + L"\\app.ico";
    WriteIcoFile(ico);
    bool hasUn = HasRes(105) && ExtractRes(105, dir + L"\\Uninstall.exe");
    if (Lower(dir) != Lower(g_appDir) && FileExists(g_ini)) CopyFileW(g_ini.c_str(), (dir + L"\\settings.ini").c_str(), FALSE);

    if (desk) MakeLink(SpecialDir(CSIDL_DESKTOPDIRECTORY) + L"\\yt-dlp Pro.lnk", dst, ico, dir);
    if (menu) MakeLink(SpecialDir(CSIDL_PROGRAMS) + L"\\yt-dlp Pro.lnk", dst, ico, dir);

    HKEY k;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kRegKey, 0, nullptr, 0, KEY_WRITE, nullptr, &k, nullptr) == ERROR_SUCCESS) {
        SetReg(k, L"InstallDir", dir);
        RegCloseKey(k);
    }
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kUninstKey, 0, nullptr, 0, KEY_WRITE, nullptr, &k, nullptr) == ERROR_SUCCESS) {
        SetReg(k, L"DisplayName", L"yt-dlp Pro");
        SetReg(k, L"Publisher", L"yt-dlp Pro");
        SetReg(k, L"DisplayVersion", L"2.0");
        SetReg(k, L"InstallLocation", dir);
        SetReg(k, L"DisplayIcon", ico);
        SetReg(k, L"UninstallString", hasUn ? L"\"" + dir + L"\\Uninstall.exe\"" : L"\"" + dst + L"\" /uninstall");
        DWORD one = 1;
        RegSetValueExW(k, L"NoModify", 0, REG_DWORD, (const BYTE*)&one, sizeof(one));
        RegSetValueExW(k, L"NoRepair", 0, REG_DWORD, (const BYTE*)&one, sizeof(one));
        RegCloseKey(k);
    }
    ShellExecuteW(nullptr, L"open", dst.c_str(), nullptr, dir.c_str(), SW_SHOWNORMAL);
    return true;
}

static bool DoUninstall(HWND owner) {
    if (MessageBoxW(owner,
                    L"هل تريد إزالة yt-dlp Pro؟\n\nسيُحذف مجلد البرنامج والاختصارات.\nملفاتك المحمّلة لن تُحذف.",
                    L"إزالة التثبيت", MB_YESNO | MB_ICONQUESTION) != IDYES)
        return false;
    DeleteFileW((SpecialDir(CSIDL_DESKTOPDIRECTORY) + L"\\yt-dlp Pro.lnk").c_str());
    DeleteFileW((SpecialDir(CSIDL_PROGRAMS) + L"\\yt-dlp Pro.lnk").c_str());
    RegDeleteKeyW(HKEY_CURRENT_USER, kUninstKey);
    RegDeleteKeyW(HKEY_CURRENT_USER, kRegKey);

    std::wstring cmd = L"cmd.exe /c ping 127.0.0.1 -n 3 >nul & rmdir /s /q \"" + g_appDir + L"\"";
    std::vector<wchar_t> buf(cmd.begin(), cmd.end());
    buf.push_back(L'\0');
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    if (CreateProcessW(nullptr, buf.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, L"C:\\", &si, &pi)) {
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
    }
    MessageBoxW(owner, L"تمت إزالة البرنامج.", L"إزالة التثبيت", MB_OK | MB_ICONINFORMATION);
    return true;
}

// ------------------------- نوافذ الحوار (شروط / تثبيت / إعدادات) -------------------------
static void StartTool(int kind);
static void ApplyThemeEverywhere();

static const wchar_t* kTermsText =
    L"شروط وأحكام استخدام yt-dlp Pro\r\n"
    L"\r\n"
    L"1) طبيعة البرنامج: هذا البرنامج واجهة مساعدة تشغّل أداتي yt-dlp وffmpeg (وaria2c اختياريًا) على جهازك. "
    L"هو لا يستضيف أي محتوى ولا يتحكم في المواقع التي تنزّل منها.\r\n"
    L"\r\n"
    L"2) الاستخدام المسموح: يُسمح بتنزيل المحتوى الذي تملكه، أو الذي يتيحه صاحبه للتنزيل، أو الذي ينص القانون في بلدك "
    L"على جواز نسخه للاستخدام الشخصي. أنت وحدك المسؤول عن التأكد من ذلك.\r\n"
    L"\r\n"
    L"3) حقوق النشر: لا يجوز استخدام البرنامج لانتهاك حقوق المؤلف أو إعادة نشر المحتوى المحمي أو بيعه دون إذن أصحابه.\r\n"
    L"\r\n"
    L"4) شروط المواقع: قد تمنع بعض المنصات (مثل يوتيوب وإنستجرام وفيسبوك وتيك توك) التنزيل في شروط خدمتها. التزامك بتلك الشروط مسؤوليتك.\r\n"
    L"\r\n"
    L"5) المحتوى المدفوع أو المحمي: لا يتجاوز البرنامج أنظمة الحماية الرقمية (DRM) ولا يُستخدم لذلك.\r\n"
    L"\r\n"
    L"6) الخصوصية: لا يجمع البرنامج أي بيانات عنك ولا يرسلها لأي جهة. يتصل بالإنترنت فقط لتنزيل المحتوى الذي تطلبه "
    L"ولتنزيل أو تحديث الأدوات (GitHub لـ yt-dlp وaria2c وDeno، وgyan.dev لـ ffmpeg). تُحفظ إعداداتك محليًا في مجلد البرنامج. وإن اخترت خيار Cookies فتُقرأ ملفات الارتباط من متصفحك على جهازك فقط وتُمرَّر إلى yt-dlp لطلب الموقع، ولا تُرسل لأي جهة أخرى.\r\n"
    L"\r\n"
    L"7) الأدوات الخارجية: yt-dlp (Unlicense) وffmpeg (LGPL/GPL) وaria2c (GPL) وDeno (MIT) برامج مستقلة لها تراخيصها الخاصة، "
    L"وتخضع لشروط مطوّريها.\r\n"
    L"\r\n"
    L"8) إخلاء المسؤولية: يُقدَّم البرنامج «كما هو» دون أي ضمان. لا يتحمل مطوّره أي مسؤولية عن أي ضرر أو خسارة بيانات "
    L"أو مخالفة قانونية ناتجة عن استخدامه.\r\n"
    L"\r\n"
    L"9) الإزالة: يمكنك إزالة البرنامج في أي وقت من زر «إزالة التثبيت» أو من «التطبيقات المثبّتة» في Windows. "
    L"لا تُحذف ملفاتك المحمّلة.\r\n"
    L"\r\n"
    L"10) الموافقة: باختيار «أوافق» فإنك تقرّ بأنك قرأت هذه الشروط وفهمتها وتلتزم بها.";

enum { DK_TERMS = 1, DK_INSTALL = 2, DK_SETTINGS = 3 };
enum { D_OK = 1, D_NO, D_BROWSE, D_PORT, D_TOOL, D_TERMS, D_TOOL2, D_TITLE = 90, D_PATH = 91, D_TXT = 92,
       D_CK1 = 40, D_CK2, D_CK3, D_CK4, D_SEL0 = 50 };

struct SetState { int theme, limit, conn, par, vq, aq, codec, cookies; bool autoUpd, saveThumb, beep, bg; };
struct Dlg {
    int kind = 0;
    bool done = false, viewOnly = false, ck1 = false, ck2 = false, ck3 = false;
    int result = 0;
    HWND owner = nullptr, hPath = nullptr, hTxt = nullptr, hOk = nullptr, hSelb[8] = {};
    std::wstring path;
    SetState ss{};
};

static std::vector<std::wstring> SetOpts(int i) {
    std::vector<std::wstring> v;
    switch (i) {
        case 0: v = {L"داكن", L"فاتح"}; break;
        case 1: for (auto s : kLimitTxt) v.push_back(s); break;
        case 2: v = {L"1 (بدون تقسيم)", L"2", L"4", L"8", L"16"}; break;
        case 3: v = {L"1", L"2", L"3", L"4", L"5", L"6"}; break;
        case 4: for (auto s : kVQ) v.push_back(s); break;
        case 5: for (auto s : kAQ) v.push_back(s); break;
        case 6: v = {L"تلقائي (الأفضل)", L"H.264 (أعلى توافقًا)"}; break;
        case 7: v = {L"بدون", L"Firefox", L"Chrome", L"Edge", L"Brave"}; break;
    }
    return v;
}
static int* SetVar(Dlg* d, int i) {
    int* p[] = {&d->ss.theme, &d->ss.limit, &d->ss.conn, &d->ss.par, &d->ss.vq, &d->ss.aq, &d->ss.codec, &d->ss.cookies};
    return p[i];
}

static void DlgBuild(HWND h, Dlg* d) {
    if (d->kind == DK_TERMS) {
        MkP(h, L"STATIC", L"الشروط والأحكام", SS_LEFT, 24, 16, 560, 34, D_TITLE, g_fTitle);
        d->hTxt = CreateWindowExW(WS_EX_RTLREADING | WS_EX_RIGHT | WS_EX_LEFTSCROLLBAR, L"EDIT", kTermsText,
                                  WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | ES_MULTILINE | ES_READONLY | WS_VSCROLL |
                                      ES_AUTOVSCROLL | ES_RIGHT,
                                  S(38), S(76), S(544), S(306), h, (HMENU)(INT_PTR)D_TXT, GetModuleHandleW(nullptr), nullptr);
        SendMessageW(d->hTxt, WM_SETFONT, (WPARAM)g_fUI, TRUE);
        SendMessageW(d->hTxt, EM_SETSEL, 0, 0);
        if (d->viewOnly) {
            MkP(h, L"BUTTON", L"إغلاق", BS_OWNERDRAW, 24, 462, 572, 46, D_NO, g_fUI);
        } else {
            MkP(h, L"BUTTON", L"لقد قرأت الشروط والأحكام وأوافق عليها", BS_OWNERDRAW, 24, 414, 572, 28, D_CK1, g_fUI);
            d->hOk = MkP(h, L"BUTTON", L"أوافق وأتابع", BS_OWNERDRAW, 24, 462, 330, 46, D_OK, g_fUI);
            MkP(h, L"BUTTON", L"لا أوافق (خروج)", BS_OWNERDRAW, 362, 462, 234, 46, D_NO, g_fUI);
            EnableWindow(d->hOk, FALSE);
        }
    } else if (d->kind == DK_INSTALL) {
        MkP(h, L"STATIC", L"تثبيت yt-dlp Pro", SS_LEFT, 24, 16, 580, 34, D_TITLE, g_fTitle);
        MkP(h, L"STATIC",
            L"اختر المكان على القرص الذي سيُثبَّت فيه البرنامج وأدواته وإعداداته. يحتاج حوالي 150 ميغابايت (مع ffmpeg).",
            SS_LEFT, 24, 62, 592, 40, 0, g_fSmall);
        MkP(h, L"STATIC", L"مكان التثبيت", SS_LEFT, 24, 116, 400, 18, 0, g_fSmall);
        d->hPath = MkP(h, L"EDIT", d->path.c_str(), ES_AUTOHSCROLL, 38, 148, 452, 24, D_PATH, g_fUI);
        MkP(h, L"BUTTON", L"استعراض", BS_OWNERDRAW, 512, 138, 104, 44, D_BROWSE, g_fUI);
        MkP(h, L"BUTTON", L"إنشاء اختصار على سطح المكتب", BS_OWNERDRAW, 24, 200, 592, 26, D_CK1, g_fUI);
        MkP(h, L"BUTTON", L"إنشاء اختصار في قائمة ابدأ", BS_OWNERDRAW, 24, 232, 592, 26, D_CK2, g_fUI);
        MkP(h, L"STATIC", L"يظهر البرنامج أيضًا في «التطبيقات المثبّتة» ويمكن إزالته في أي وقت.", SS_LEFT, 24, 274, 592, 20, 0,
            g_fSmall);
        MkP(h, L"BUTTON", L"تثبيت", BS_OWNERDRAW, 24, 336, 230, 50, D_OK, g_fUI);
        MkP(h, L"BUTTON", L"تشغيل بدون تثبيت", BS_OWNERDRAW, 262, 336, 230, 50, D_PORT, g_fUI);
        MkP(h, L"BUTTON", L"إلغاء", BS_OWNERDRAW, 500, 336, 116, 50, D_NO, g_fUI);
    } else {  // الإعدادات
        MkP(h, L"STATIC", L"الإعدادات", SS_LEFT, 24, 14, 400, 34, D_TITLE, g_fTitle);
        const wchar_t* labels[8] = {L"المظهر (فاتح / داكن)", L"الحد من سرعة التنزيل", L"أجزاء التنزيل (اتصالات لكل ملف)",
                                    L"عدد التنزيلات المتوازية", L"الجودة المفضّلة للفيديو", L"الصيغة المفضّلة للموسيقى",
                                    L"ترميز الفيديو المفضّل", L"Cookies (إنستجرام / فيسبوك)"};
        for (int i = 0; i < 8; i++) {
            int y = 58 + i * 46;
            MkP(h, L"STATIC", labels[i], SS_LEFT, 24, y + 9, 270, 22, 0, g_fUI);
            d->hSelb[i] = MkP(h, L"BUTTON", L"", BS_OWNERDRAW, 300, y, 256, 42, D_SEL0 + i, g_fUI);
            SetWindowTextW(d->hSelb[i], SetOpts(i)[*SetVar(d, i)].c_str());
        }
        MkP(h, L"BUTTON", L"تحديث yt-dlp تلقائيًا عند كل تشغيل", BS_OWNERDRAW, 24, 436, 532, 26, D_CK1, g_fUI);
        MkP(h, L"BUTTON", L"حفظ الصورة المصغّرة كملف منفصل أيضًا", BS_OWNERDRAW, 24, 464, 532, 26, D_CK2, g_fUI);
        MkP(h, L"BUTTON", L"تنبيه صوتي عند انتهاء القائمة", BS_OWNERDRAW, 24, 492, 532, 26, D_CK3, g_fUI);
        MkP(h, L"BUTTON", L"الإغلاق والتصغير يُخفيان البرنامج في الخلفية (أيقونة الإشعارات)", BS_OWNERDRAW, 24, 520, 532, 26, D_CK4, g_fUI);
        MkP(h, L"BUTTON", L"تنزيل aria2c", BS_OWNERDRAW, 24, 560, 172, 44, D_TOOL, g_fUI);
        MkP(h, L"BUTTON", L"تنزيل Deno (يوتيوب)", BS_OWNERDRAW, 204, 560, 172, 44, D_TOOL2, g_fUI);
        MkP(h, L"BUTTON", L"الشروط والأحكام", BS_OWNERDRAW, 384, 560, 172, 44, D_TERMS, g_fUI);
        MkP(h, L"BUTTON", L"حفظ", BS_OWNERDRAW, 24, 616, 330, 48, D_OK, g_fUI);
        MkP(h, L"BUTTON", L"إلغاء", BS_OWNERDRAW, 362, 616, 194, 48, D_NO, g_fUI);
    }
}

static bool* DlgCheck(Dlg* d, int id) {
    if (id == D_CK1) return d->kind == DK_SETTINGS ? &d->ss.autoUpd : &d->ck1;
    if (id == D_CK2) return d->kind == DK_SETTINGS ? &d->ss.saveThumb : &d->ck2;
    if (id == D_CK3) return &d->ss.beep;
    if (id == D_CK4) return &d->ss.bg;
    return nullptr;
}

static RECT PanelFor(HWND dlg, HWND edit) {
    RECT r;
    GetWindowRect(edit, &r);
    MapWindowPoints(nullptr, dlg, (POINT*)&r, 2);
    InflateRect(&r, S(12), S(9));
    return r;
}

static int ShowDialog(Dlg& d, HWND owner, int cw, int ch, const wchar_t* title);

static LRESULT CALLBACK DlgProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    Dlg* d = (Dlg*)GetWindowLongPtrW(h, GWLP_USERDATA);
    switch (m) {
    case WM_NCCREATE:
        SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)((CREATESTRUCTW*)l)->lpCreateParams);
        break;
    case WM_CREATE:
        DlgBuild(h, (Dlg*)((CREATESTRUCTW*)l)->lpCreateParams);
        return 0;
    case WM_ERASEBKGND: {
        RECT r;
        GetClientRect(h, &r);
        FillRect((HDC)w, &r, g_brBg);
        return 1;
    }
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        if (d) {
            if (d->hTxt) RR(dc, PanelFor(h, d->hTxt), S(10), C_PANEL, C_BORD);
            if (d->hPath) RR(dc, PanelFor(h, d->hPath), S(10), C_PANEL, C_BORD);
        }
        EndPaint(h, &ps);
        return 0;
    }
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORSTATIC: {
        HDC dc = (HDC)w;
        HWND c = (HWND)l;
        bool inPanel = d && (c == d->hTxt || c == d->hPath);
        SetBkColor(dc, inPanel ? C_PANEL : C_BG);
        SetTextColor(dc, (inPanel || GetDlgCtrlID(c) == D_TITLE) ? C_TEXT : C_MUTED);
        return (LRESULT)(inPanel ? g_brPanel : g_brBg);
    }
    case WM_MEASUREITEM:
        if (MenuMeasure((MEASUREITEMSTRUCT*)l)) return TRUE;
        break;
    case WM_DRAWITEM: {
        auto* di = (DRAWITEMSTRUCT*)l;
        if (MenuDraw(di)) return TRUE;
        int id = (int)di->CtlID;
        if (id >= D_SEL0 && id < D_SEL0 + 8) DrawSelect(di);
        else if (id >= D_CK1 && id <= D_CK4) DrawCheck(di, d && *DlgCheck(d, id));
        else if (id == D_OK) DrawBtn(di, C_ACC, RGB(255, 255, 255), NOCLR, C_ACC);
        else if (id == D_NO) DrawBtn(di, C_PANEL, C_TEXT, C_BORD, C_RED);
        else DrawBtn(di, C_PANEL, C_TEXT, C_BORD, C_ACC);
        return TRUE;
    }
    case WM_COMMAND: {
        if (!d) break;
        int id = LOWORD(w);
        if (id >= D_SEL0 && id < D_SEL0 + 8) {
            int i = id - D_SEL0;
            auto opts = SetOpts(i);
            int r = ShowSelect(h, d->hSelb[i], opts, *SetVar(d, i));
            if (r >= 0) {
                *SetVar(d, i) = r;
                SetWindowTextW(d->hSelb[i], opts[r].c_str());
            }
            return 0;
        }
        switch (id) {
        case D_CK1:
        case D_CK2:
        case D_CK3:
        case D_CK4: {
            bool* b = DlgCheck(d, id);
            *b = !*b;
            InvalidateRect((HWND)l, nullptr, FALSE);
            if (d->kind == DK_TERMS && d->hOk) EnableWindow(d->hOk, d->ck1);
            return 0;
        }
        case D_BROWSE: {
            wchar_t path[MAX_PATH] = L"";
            BROWSEINFOW bi{};
            bi.hwndOwner = h;
            bi.lpszTitle = L"اختر مكان التثبيت";
            bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
            PIDLIST_ABSOLUTE pidl = SHBrowseForFolderW(&bi);
            if (pidl) {
                if (SHGetPathFromIDListW(pidl, path)) {
                    std::wstring p = path;
                    if (p.back() != L'\\') p += L"\\";
                    SetWindowTextW(d->hPath, (p + L"YtDlpApp").c_str());
                }
                CoTaskMemFree(pidl);
            }
            return 0;
        }
        case D_OK:
            if (d->kind == DK_INSTALL) d->path = Trim(GetText(d->hPath));
            d->result = 1;
            d->done = true;
            return 0;
        case D_PORT: d->result = 2; d->done = true; return 0;
        case D_NO: d->result = 0; d->done = true; return 0;
        case D_TOOL: StartTool(1); return 0;
        case D_TOOL2: StartTool(2); return 0;
        case D_TERMS: {
            Dlg t;
            t.kind = DK_TERMS;
            t.viewOnly = true;
            ShowDialog(t, h, 620, 536, L"الشروط والأحكام");
            return 0;
        }
        }
        break;
    }
    case WM_CLOSE:
        if (d) { d->result = 0; d->done = true; }
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

static int ShowDialog(Dlg& d, HWND owner, int cw, int ch, const wchar_t* title) {
    static bool reg = false;
    if (!reg) {
        WNDCLASSW wc{};
        wc.lpfnWndProc = DlgProc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.hIcon = g_hIcon;
        wc.lpszClassName = L"YtDlpProDlg";
        RegisterClassW(&wc);
        reg = true;
    }
    d.owner = owner;
    d.done = false;
    RECT r{0, 0, S(cw), S(ch)};
    DWORD st = WS_CAPTION | WS_SYSMENU;
    AdjustWindowRect(&r, st, FALSE);
    RECT wa{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    int ww = r.right - r.left, wh = r.bottom - r.top;
    int x = wa.left + (wa.right - wa.left - ww) / 2, y = wa.top + (wa.bottom - wa.top - wh) / 2;
    HWND h = CreateWindowExW(0, L"YtDlpProDlg", title, st, x, std::max<int>(wa.top, y), ww, wh, owner, nullptr,
                             GetModuleHandleW(nullptr), &d);
    if (!h) return 0;
    if (owner) EnableWindow(owner, FALSE);
    ApplyTitleBar(h);
    ShowWindow(h, SW_SHOW);
    UpdateWindow(h);
    if (d.kind == DK_TERMS && d.hTxt) SetFocus(d.hTxt);
    MSG msg;
    while (!d.done && GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    if (owner) EnableWindow(owner, TRUE);
    DestroyWindow(h);
    if (owner) SetForegroundWindow(owner);
    return d.result;
}

static bool ShowTermsIfNeeded() {
    if (GetPrivateProfileIntW(L"app", L"terms", 0, g_ini.c_str()) == 1) return true;
    Dlg d;
    d.kind = DK_TERMS;
    if (ShowDialog(d, nullptr, 620, 536, L"yt-dlp Pro — الشروط والأحكام") != 1) return false;
    WritePrivateProfileStringW(L"app", L"terms", L"1", g_ini.c_str());
    return true;
}

// عرض نافذة التثبيت. يعيد: 1 تثبيت (تمّ)، 2 تشغيل بدون تثبيت، 0 إلغاء
static int ShowInstaller(HWND owner) {
    Dlg d;
    d.kind = DK_INSTALL;
    d.path = g_appDir;
    d.ck1 = true;
    d.ck2 = true;
    int r = ShowDialog(d, owner, 640, 410, L"yt-dlp Pro — التثبيت");
    if (r == 1) return DoInstall(d.path, d.ck1, d.ck2) ? 1 : 3;
    return r;
}

// ------------------------- الإخفاء في الخلفية (أيقونة الإشعارات) -------------------------
static void TrayAdd() {
    if (g_trayOn) return;
    NOTIFYICONDATAW n{};
    n.cbSize = sizeof(n);
    n.hWnd = hMain;
    n.uID = 1;
    n.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    n.uCallbackMessage = WM_TRAY;
    n.hIcon = g_hIcon;
    wcsncpy(n.szTip, L"yt-dlp Pro", 127);
    Shell_NotifyIconW(NIM_ADD, &n);
    g_trayOn = true;
}
static void TrayRemove() {
    if (!g_trayOn) return;
    NOTIFYICONDATAW n{};
    n.cbSize = sizeof(n);
    n.hWnd = hMain;
    n.uID = 1;
    Shell_NotifyIconW(NIM_DELETE, &n);
    g_trayOn = false;
}
static void TrayBalloon(const wchar_t* title, const wchar_t* text) {
    if (!g_trayOn) return;
    NOTIFYICONDATAW n{};
    n.cbSize = sizeof(n);
    n.hWnd = hMain;
    n.uID = 1;
    n.uFlags = NIF_INFO;
    wcsncpy(n.szInfoTitle, title, 63);
    wcsncpy(n.szInfo, text, 255);
    n.dwInfoFlags = NIIF_INFO;
    Shell_NotifyIconW(NIM_MODIFY, &n);
}
static void HideToTray() {
    TrayAdd();
    ShowWindow(hMain, SW_HIDE);
    static bool told = false;
    if (!told) {
        told = true;
        TrayBalloon(L"yt-dlp Pro", L"البرنامج يعمل في الخلفية. اضغط على الأيقونة لفتحه.");
    }
}
static void ShowFromTray() {
    ShowWindow(hMain, SW_SHOW);
    ShowWindow(hMain, SW_RESTORE);
    SetForegroundWindow(hMain);
    TrayRemove();
}

// ------------------------- منطق القائمة -------------------------
static Item* FindItem(int id) {
    for (auto& i : g_q) if (i.id == id) return &i;
    return nullptr;
}
static int IndexOf(int id) {
    for (size_t i = 0; i < g_q.size(); i++) if (g_q[i].id == id) return (int)i;
    return -1;
}
static int RunningCount() {
    int n = 0;
    for (auto& i : g_q) if (i.st == ST_RUN) n++;
    return n;
}
static void InvalidateItem(int id) {
    int idx = IndexOf(id);
    if (idx < 0) return;
    RECT rc;
    if (SendMessageW(hList, LB_GETITEMRECT, idx, (LPARAM)&rc) != LB_ERR) InvalidateRect(hList, &rc, FALSE);
}
static int OverallProg() {
    if (g_q.empty()) return 0;
    long sum = 0;
    for (auto& i : g_q) sum += (i.st == ST_DONE) ? 1000 : i.prog;
    return (int)(sum / (long)g_q.size());
}

static void UpdateButtons() {
    bool running = RunningCount() > 0;
    EnableWindow(hGo, !g_maint);
    EnableWindow(hPause, running);
    EnableWindow(hUpd, !g_maint && !running);
    EnableWindow(hRemove, SendMessageW(hList, LB_GETCURSEL, 0, 0) != LB_ERR);
    int done = 0;
    for (auto& i : g_q) if (i.st == ST_DONE) done++;
    EnableWindow(hClear, done > 0);
    std::wstring c = std::to_wstring(g_q.size()) + L" عناصر";
    if (running) c += L"  ·  " + std::to_wstring(RunningCount()) + L" جارية";
    if (done) c += L"  ·  " + std::to_wstring(done) + L" مكتملة";
    SetWindowTextW(hCount, c.c_str());
    ShowWindow(hEmpty, g_q.empty() ? SW_SHOW : SW_HIDE);
    InvalidateRect(hBar, nullptr, FALSE);
}

static void RefreshList() {
    int top = (int)SendMessageW(hList, LB_GETTOPINDEX, 0, 0);
    int sel = (int)SendMessageW(hList, LB_GETCURSEL, 0, 0);
    SendMessageW(hList, WM_SETREDRAW, FALSE, 0);
    SendMessageW(hList, LB_RESETCONTENT, 0, 0);
    for (auto& it : g_q) SendMessageW(hList, LB_ADDSTRING, 0, (LPARAM)it.id);
    if (top != LB_ERR) SendMessageW(hList, LB_SETTOPINDEX, top, 0);
    if (sel != LB_ERR && sel < (int)g_q.size()) SendMessageW(hList, LB_SETCURSEL, sel, 0);
    SendMessageW(hList, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(hList, nullptr, TRUE);
    UpdateButtons();
}

static std::wstring PlatformOf(const std::wstring& url) {
    std::wstring u = Lower(url);
    auto has = [&](const wchar_t* k) { return u.find(k) != std::wstring::npos; };
    if (has(L"instagram.com")) return L"Instagram";
    if (has(L"facebook.com") || has(L"fb.watch") || has(L"fb.com")) return L"Facebook";
    if (has(L"tiktok.com")) return L"TikTok";
    if (has(L"youtube.com") || has(L"youtu.be")) return L"YouTube";
    if (has(L"twitter.com") || has(L"x.com/")) return L"X";
    return L"";
}

static std::wstring TagFor(const Item& it) {
    std::wstring plat = PlatformOf(it.url);
    std::wstring t = plat.empty() ? std::wstring() : plat + L" · ";
    t += (it.mode == 0 ? L"فيديو · " : L"موسيقى · ");
    t += (it.mode == 0 ? kVQ[it.q] : kAQ[it.q]);
    if (it.pl) t += L" · قائمة تشغيل";
    else if (it.clip) t += L" · مقتطف " + (it.from.empty() ? std::wstring(L"0") : it.from) + L"–" + (it.to.empty() ? std::wstring(L"النهاية") : it.to);
    if (it.thumb) t += L" · صورة";
    if (it.subs) t += it.mode == 0 ? L" · ترجمة" : L" · كلمات";
    return t;
}

// ------------------------- الصور المصغّرة وعناوين الفيديوهات -------------------------
struct Meta { int id; bool ok; std::wstring title, jpg; };

static HBITMAP LoadThumb(const std::wstring& path) {
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return nullptr;
    DWORD sz = GetFileSize(f, nullptr), rd = 0;
    if (sz == 0 || sz > (20u << 20)) { CloseHandle(f); return nullptr; }
    HGLOBAL hg = GlobalAlloc(GMEM_MOVEABLE, sz);
    if (!hg) { CloseHandle(f); return nullptr; }
    void* p = GlobalLock(hg);
    ReadFile(f, p, sz, &rd, nullptr);
    GlobalUnlock(hg);
    CloseHandle(f);
    IStream* st = nullptr;
    if (FAILED(CreateStreamOnHGlobal(hg, TRUE, &st))) { GlobalFree(hg); return nullptr; }
    IPicture* pic = nullptr;
    HRESULT hr = OleLoadPicture(st, (LONG)sz, FALSE, IID_IPicture, (void**)&pic);
    st->Release();
    if (FAILED(hr) || !pic) return nullptr;

    OLE_XSIZE_HIMETRIC hw = 0;
    OLE_YSIZE_HIMETRIC hh = 0;
    pic->get_Width(&hw);
    pic->get_Height(&hh);
    int w = S(96), h = S(54);
    HDC sdc = GetDC(nullptr);
    HDC mem = CreateCompatibleDC(sdc);
    HBITMAP bmp = CreateCompatibleBitmap(sdc, w, h);
    HGDIOBJ old = SelectObject(mem, bmp);
    RECT rc{0, 0, w, h};
    FillRect(mem, &rc, g_brPanel);
    SetStretchBltMode(mem, HALFTONE);
    SetBrushOrgEx(mem, 0, 0, nullptr);
    if (hw > 0 && hh > 0) {  // قصّ بنسبة 16:9 من الوسط
        double dstA = (double)w / h, srcA = (double)hw / hh;
        LONG sw = hw, shh = hh, sx = 0, sy = 0;
        if (srcA > dstA) { sw = (LONG)(hh * dstA); sx = (hw - sw) / 2; }
        else { shh = (LONG)(hw / dstA); sy = (hh - shh) / 2; }
        pic->Render(mem, 0, 0, w, h, sx, sy + shh, sw, -shh, nullptr);
    }
    SelectObject(mem, old);
    DeleteDC(mem);
    ReleaseDC(nullptr, sdc);
    pic->Release();
    return bmp;
}

static void MetaWorker(int id, std::wstring url, bool pl) {
    Meta* m = new Meta{id, false, L"", L""};
    std::wstring dir = g_appDir + L"\\thumbs";
    MakeDirs(dir);
    std::wstring src = dir + L"\\" + std::to_wstring(id) + L".src";
    std::wstring jpg = dir + L"\\" + std::to_wstring(id) + L".jpg";

    std::wstring cmd = YtCommand() + JsRuntimeArg() + CookieArgs() + L" --no-warnings --skip-download --playlist-items 1 " +
                       (pl ? L"--yes-playlist" : L"--no-playlist") +
                       L" --print \"%(title)s\" --print \"%(thumbnail)s\" -- \"" + url + L"\"";
    auto noop = [](const std::string&) {};
    std::vector<std::string> out;
    DWORD rc = RunProcess(cmd, [&](const std::string& l) { if (!l.empty()) out.push_back(l); }, nullptr);
    if (rc == 0 && out.size() >= 2) {
        std::wstring title = Utf8ToW(out[out.size() - 2]);
        std::wstring turl = Trim(Utf8ToW(out[out.size() - 1]));
        if (title != L"NA") m->title = title;
        if (turl.rfind(L"http", 0) == 0 && turl.find(L'"') == std::wstring::npos) {
            RunProcess(L"curl.exe -L --fail --silent --max-time 25 -o \"" + src + L"\" \"" + turl + L"\"", noop, nullptr);
            if (FileExists(src)) {
                if (FileExists(BinPath(L"ffmpeg.exe"))) {
                    RunProcess(L"\"" + BinPath(L"ffmpeg.exe") + L"\" -y -loglevel error -i \"" + src +
                                   L"\" -frames:v 1 -vf scale=320:-2 \"" + jpg + L"\"",
                               noop, nullptr);
                } else if (Lower(turl).find(L".jpg") != std::wstring::npos || Lower(turl).find(L".jpeg") != std::wstring::npos) {
                    MoveFileExW(src.c_str(), jpg.c_str(), MOVEFILE_REPLACE_EXISTING);
                }
                DeleteFileW(src.c_str());
                if (FileExists(jpg)) { m->jpg = jpg; m->ok = true; }
            }
        }
        if (!m->ok && !m->title.empty()) m->ok = true;  // العنوان وحده يكفي
    }
    PostMessageW(hMain, WM_APP_META, id, (LPARAM)m);
}

static void MetaPump() {
    if (!FileExists(BinPath(L"yt-dlp.exe"))) return;
    for (auto& it : g_q) {
        if (g_metaRunning >= 2) break;
        if (it.meta == 0) {
            it.meta = 1;
            g_metaRunning++;
            std::thread(MetaWorker, it.id, it.url, it.pl).detach();
        }
    }
}

static bool AddUrl(const std::wstring& raw) {
    std::wstring url = Trim(raw);
    if (url.empty() || url.find(L'"') != std::wstring::npos) return false;
    // رابط بدون https:// (مثل instagram.com/reel/...): نضيفها تلقائيًا
    if (url.find(L"://") == std::wstring::npos && url.find(L'.') != std::wstring::npos &&
        url.find(L' ') == std::wstring::npos && url.rfind(L"ytsearch", 0) != 0)
        url = L"https://" + url;
    Item it;
    it.id = g_nextId++;
    it.url = url;
    it.title = url;
    it.mode = g_mode;
    it.q = g_mode == 0 ? g_vq : g_aq;
    it.pl = g_pl;
    it.clip = g_clip && !g_pl;
    if (it.clip) {
        it.from = Trim(GetText(hFrom));
        it.to = Trim(GetText(hTo));
    }
    it.thumb = g_thumb;
    it.subs = g_subs;
    it.tag = TagFor(it);
    g_q.push_back(it);
    MetaPump();
    return true;
}

static void Pump();

static bool AddFromEdit() {
    std::wstring t = Trim(GetText(hUrl));
    if (t.empty()) { SetStatus(L"أدخل رابطًا أولًا."); return false; }
    if (g_clip && !g_pl) {
        if (!ValidTime(Trim(GetText(hFrom))) || !ValidTime(Trim(GetText(hTo)))) {
            SetStatus(L"وقت المقتطف غير صالح. استخدم الشكل 01:30 أو 00:01:30 أو ثواني.");
            return false;
        }
    }
    if (!AddUrl(t)) { SetStatus(L"الرابط غير صالح."); return false; }
    SetWindowTextW(hUrl, L"");
    RefreshList();
    SendMessageW(hList, LB_SETTOPINDEX, (WPARAM)(g_q.size() - 1), 0);
    SetStatus(g_active ? L"أُضيف إلى القائمة وسيبدأ تلقائيًا." : L"أُضيف إلى القائمة. اضغط «بدء / استئناف».");
    if (g_active) Pump();
    return true;
}

static std::vector<std::wstring> ClipboardLines() {
    std::vector<std::wstring> out;
    if (!OpenClipboard(hMain)) return out;
    HANDLE h = GetClipboardData(CF_UNICODETEXT);
    if (h) {
        const wchar_t* p = (const wchar_t*)GlobalLock(h);
        if (p) {
            std::wstring all = p, cur;
            GlobalUnlock(h);
            for (wchar_t c : all + L"\n") {
                if (c == L'\n' || c == L'\r') { cur = Trim(cur); if (!cur.empty()) out.push_back(cur); cur.clear(); }
                else cur += c;
            }
        }
    }
    CloseClipboard();
    return out;
}

static void PasteClipboard(bool silent) {
    auto lines = ClipboardLines();
    std::vector<std::wstring> urls;
    for (auto& l : lines) if (l.rfind(L"http", 0) == 0) urls.push_back(l);
    if (urls.size() > 1 && !silent) {
        int n = 0;
        for (auto& u : urls) if (AddUrl(u)) n++;
        RefreshList();
        SetStatus(L"أُضيف " + std::to_wstring(n) + L" رابط إلى القائمة.");
        if (g_active) Pump();
    } else if (urls.size() == 1) {
        SetWindowTextW(hUrl, urls[0].c_str());
    } else if (!silent && !lines.empty()) {
        SetWindowTextW(hUrl, lines[0].c_str());
    }
}

static void StartItem(Item& it) {
    it.st = ST_RUN;
    it.stop = 0;
    it.err.clear();
    it.info = L"جاري التحضير...";
    it.job = std::make_shared<std::atomic<HANDLE>>(nullptr);
    Job j;
    j.id = it.id;
    j.url = it.url;
    j.base = Trim(GetText(hDir));
    j.from = it.from;
    j.to = it.to;
    j.mode = it.mode;
    j.q = it.q;
    j.limit = g_limit;
    j.conn = g_conn;
    j.codec = g_codec;
    j.pl = it.pl;
    j.clip = it.clip;
    j.thumb = it.thumb;
    j.subs = it.subs;
    j.saveThumb = g_saveThumb;
    j.useAria = kConnV[g_conn] > 1 && FileExists(BinPath(L"aria2c.exe"));
    j.extra = CookieArgs();
    j.job = it.job;
    std::thread(Worker, j).detach();
}

static void Pump() {
    if (!g_active) return;
    int maxPar = kParV[g_par];
    while (RunningCount() < maxPar) {
        Item* nx = nullptr;
        for (auto& i : g_q) if ((i.st == ST_WAIT || i.st == ST_PAUSED) && !i.hold) { nx = &i; break; }
        if (!nx) break;
        StartItem(*nx);
    }
    if (RunningCount() == 0) {
        g_active = false;
        SetStatus(L"اكتملت القائمة.");
        if (g_beep) MessageBeep(MB_ICONASTERISK);
        if (!IsWindowVisible(hMain)) TrayBalloon(L"yt-dlp Pro", L"اكتملت جميع التنزيلات.");
    } else {
        SetStatus(L"جاري التحميل...");
    }
    RefreshList();
}

static void StartQueue() {
    if (g_maint) return;
    if (!Trim(GetText(hUrl)).empty()) AddFromEdit();
    std::wstring dir = Trim(GetText(hDir));
    if (dir.empty() || dir.find(L'"') != std::wstring::npos) { SetStatus(L"مجلد الحفظ غير صالح."); return; }
    bool any = false;
    for (auto& it : g_q) {
        it.hold = false;
        if (it.st == ST_FAIL) { it.st = ST_WAIT; it.prog = 0; }
        if (it.st == ST_WAIT || it.st == ST_PAUSED) any = true;
    }
    if (!any) { SetStatus(L"لا توجد عناصر للتحميل. أضف رابطًا أولًا."); return; }
    SaveSettings();
    g_active = true;
    Pump();
}

static void PauseAll() {
    g_active = false;
    for (auto& it : g_q) {
        if (it.st == ST_RUN) { it.stop = 1; KillJob(it.job); }
    }
    SetStatus(L"جاري الإيقاف المؤقت...");
    UpdateButtons();
}

static void RemoveSelected() {
    int sel = (int)SendMessageW(hList, LB_GETCURSEL, 0, 0);
    if (sel == LB_ERR || sel >= (int)g_q.size()) return;
    Item& it = g_q[sel];
    if (it.st == ST_RUN) {
        it.stop = 2;
        KillJob(it.job);
        SetStatus(L"جاري إلغاء العنصر...");
        return;
    }
    g_q.erase(g_q.begin() + sel);
    RefreshList();
}

static void ClearDone() {
    g_q.erase(std::remove_if(g_q.begin(), g_q.end(), [](const Item& i) { return i.st == ST_DONE; }), g_q.end());
    RefreshList();
}

static void StartMaintain(bool update) {
    if (g_maint || RunningCount() > 0) return;
    g_maint = true;
    UpdateButtons();
    SetStatus(update ? L"جاري التحقق من التحديثات..." : L"جاري التحقق من الملفات...");
    std::thread(Maintain, update).detach();
}

static void StartTool(int kind) {
    if (g_maint || RunningCount() > 0) {
        SetStatus(L"انتظر انتهاء العملية الجارية ثم أعد المحاولة.");
        return;
    }
    g_maint = true;
    UpdateButtons();
    std::thread(ToolWorker, kind).detach();
}

static void BrowseFolder() {
    wchar_t path[MAX_PATH] = L"";
    BROWSEINFOW bi{};
    bi.hwndOwner = hMain;
    bi.lpszTitle = L"اختر مجلد الحفظ";
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    PIDLIST_ABSOLUTE pidl = SHBrowseForFolderW(&bi);
    if (pidl) {
        if (SHGetPathFromIDListW(pidl, path)) SetWindowTextW(hDir, path);
        CoTaskMemFree(pidl);
    }
}

static void OpenFolder() {
    std::wstring d = Trim(GetText(hDir));
    if (d.empty()) return;
    MakeDirs(d);
    ShellExecuteW(nullptr, L"open", d.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

// ------------------------- مراقب سرعة الإنترنت -------------------------
static std::map<DWORD, std::pair<DWORD, DWORD>> g_ifPrev;
static DWORD g_ifTick = 0;

static std::wstring FmtSpeed(double bps) {
    char b[48];
    if (bps < 1024) snprintf(b, sizeof(b), "%.0f B/s", bps);
    else if (bps < 1024.0 * 1024) snprintf(b, sizeof(b), "%.0f KB/s", bps / 1024);
    else snprintf(b, sizeof(b), "%.1f MB/s", bps / (1024.0 * 1024));
    return Utf8ToW(b);
}

static void PollNet() {
    ULONG sz = 0;
    GetIfTable(nullptr, &sz, FALSE);
    if (!sz) return;
    std::vector<BYTE> buf(sz);
    PMIB_IFTABLE t = (PMIB_IFTABLE)buf.data();
    if (GetIfTable(t, &sz, FALSE) != NO_ERROR) return;
    DWORD now = GetTickCount();
    double dt = g_ifTick ? (double)(DWORD)(now - g_ifTick) / 1000.0 : 0;
    g_ifTick = now;
    double in = 0, out = 0;
    for (DWORD i = 0; i < t->dwNumEntries; i++) {
        const MIB_IFROW& r = t->table[i];
        if (r.dwType == MIB_IF_TYPE_LOOPBACK || r.dwOperStatus < 4) continue;
        auto it = g_ifPrev.find(r.dwIndex);
        if (it != g_ifPrev.end() && dt > 0) {
            in += (double)(DWORD)(r.dwInOctets - it->second.first);
            out += (double)(DWORD)(r.dwOutOctets - it->second.second);
        }
        g_ifPrev[r.dwIndex] = {r.dwInOctets, r.dwOutOctets};
    }
    if (dt > 0 && hSpeed) {
        std::wstring s = L"↓ " + FmtSpeed(in / dt) + L"     ↑ " + FmtSpeed(out / dt);
        if (GetText(hSpeed) != s) SetWindowTextW(hSpeed, s.c_str());
    }
}

// ------------------------- واجهة الشاشة الرئيسية -------------------------
static std::vector<std::wstring> QualityOpts() {
    std::vector<std::wstring> v;
    if (g_mode == 0) for (auto s : kVQ) v.push_back(s);
    else for (auto s : kAQ) v.push_back(s);
    return v;
}
static void ApplyModeUI() {
    SetWindowTextW(hSel, QualityOpts()[g_mode == 0 ? g_vq : g_aq].c_str());
    SetWindowTextW(hLblQ, g_mode == 0 ? L"جودة الفيديو" : L"صيغة الموسيقى");
    SetWindowTextW(hRng[0], g_mode == 0 ? L"الفيديو كاملًا" : L"الأغنية كاملة");
    for (HWND b : {hMode[0], hMode[1], hSel}) InvalidateRect(b, nullptr, FALSE);
}

static RECT g_pan[8];
static int g_npan = 0;
static void AddPan(int x, int y, int w, int h) { g_pan[g_npan++] = RECT{S(x), S(y), S(x + w), S(y + h)}; }
static HDWP g_dwp = nullptr;
static void Mv(HWND h, int x, int y, int w, int hh) {
    int px = S(x), py = S(y), pw = S(std::max(1, w)), ph = S(std::max(1, hh));
    if (g_dwp) {
        HDWP n = DeferWindowPos(g_dwp, h, nullptr, px, py, pw, ph, SWP_NOZORDER | SWP_NOACTIVATE);
        if (n) { g_dwp = n; return; }
        g_dwp = nullptr;
    }
    MoveWindow(h, px, py, pw, ph, TRUE);
}

static void Relayout() {
    if (!hList || !hMain) return;
    RECT rc;
    GetClientRect(hMain, &rc);
    int W = MulDiv(rc.right, 96, g_dpi), H = MulDiv(rc.bottom, 96, g_dpi);
    if (W < 400 || H < 400) return;
    int cw = W - 48;
    g_npan = 0;
    g_dwp = BeginDeferWindowPos(64);

    // الترويسة
    Mv(hTitle, 24, 12, 200, 36);
    int updX = W - 24 - 100;
    Mv(hUpd, updX, 12, 100, 36);
    int setX = updX - 6 - 110;
    Mv(hSet, setX, 12, 110, 36);
    Mv(hSpeed, 226, 20, setX - 12 - 226, 22);

    // الرابط
    Mv(hLblUrl, 24, 58, cw, 18);
    int addW = 170, pasteW = 80;
    int addX = W - 24 - addW, pasteX = addX - 6 - pasteW, upW = pasteX - 6 - 24;
    AddPan(24, 80, upW, 40);
    Mv(hUrl, 38, 88, upW - 28, 24);
    Mv(hPaste, pasteX, 78, pasteW, 44);
    Mv(hAdd, addX, 78, addW, 44);

    // النوع / الجودة / النطاق
    int y = 132;
    int modeW = 112;
    int R = cw - (modeW * 2 + 4) - 12;
    int selX = 24 + modeW * 2 + 4 + 12;
    int selW = R * 42 / 100;
    int rngX = selX + selW + 8, rngW = cw - (rngX - 24);
    Mv(hLblType, 24, y, 200, 18);
    Mv(hLblQ, selX, y, selW, 18);
    Mv(hLblRange, rngX, y, rngW, 18);
    Mv(hMode[0], 24, y + 18, modeW, 40);
    Mv(hMode[1], 24 + modeW + 4, y + 18, modeW, 40);
    Mv(hSel, selX, y + 18, selW, 40);
    int rw = (rngW - 4) / 2;
    Mv(hRng[0], rngX, y + 18, rw, 40);
    Mv(hRng[1], rngX + rw + 4, y + 18, rw, 40);

    // خيارات
    y = 198;
    int cwid = cw / 3;
    Mv(hPL, 24, y, cwid, 26);
    Mv(hThumb, 24 + cwid, y, cwid, 26);
    Mv(hSubs, 24 + cwid * 2, y, cwid, 26);

    // صف المقتطف
    y = 232;
    for (HWND c : {hLblFrom, hLblTo, hLblHint, hFrom, hTo}) ShowWindow(c, g_clip ? SW_SHOW : SW_HIDE);
    if (g_clip) {
        Mv(hLblFrom, 24, y + 10, 30, 20);
        AddPan(56, y, 130, 36);
        Mv(hFrom, 68, y + 6, 106, 24);
        Mv(hLblTo, 204, y + 10, 30, 20);
        AddPan(236, y, 130, 36);
        Mv(hTo, 248, y + 6, 106, 24);
        Mv(hLblHint, 382, y + 10, std::max(40, cw - 358), 20);
        y += 46;
    } else {
        y += 4;
    }

    // مجلد الحفظ
    int yF = y;
    Mv(hLblFolder, 24, yF, cw, 18);
    int brW = 110, dirW = cw - brW - 6;
    AddPan(24, yF + 20, dirW, 40);
    Mv(hDir, 38, yF + 28, dirW - 28, 24);
    Mv(hBrowse, W - 24 - brW, yF + 18, brW, 44);

    // قائمة الانتظار
    int yQ = yF + 70;
    Mv(hLblQueue, 24, yQ, 300, 18);
    Mv(hCount, W - 24 - 340, yQ, 340, 18);
    int listY = yQ + 22;
    int avail = H - listY - 158;
    int logH = std::clamp(avail * 30 / 100, 50, 200);
    int listH = avail - logH;
    if (listH < 150) { listH = 150; logH = std::max(40, avail - 150); }
    AddPan(24, listY, cw, listH);
    Mv(hList, 26, listY + 2, cw - 4, listH - 4);
    Mv(hEmpty, 26, listY + listH / 2 - 12, cw - 4, 24);

    // الأزرار
    int ay = listY + listH + 10;
    int fixed = 130 + 130 + 150 + 18;
    int goW = std::max(120, cw - fixed);
    Mv(hGo, 24, ay, goW, 46);
    Mv(hPause, 24 + goW + 6, ay, 130, 46);
    Mv(hRemove, 24 + goW + 6 + 136, ay, 130, 46);
    Mv(hClear, 24 + goW + 6 + 272, ay, cw - goW - 6 - 272, 46);

    // التقدم العام والحالة والسجل
    int by = ay + 46 + 8;
    Mv(hBar, 24, by, cw, 12);
    Mv(hStatus, 24, by + 18, cw, 20);
    int logY = by + 18 + 20 + 8;
    AddPan(24, logY, cw, logH);
    Mv(hLog, 34, logY + 8, cw - 20, logH - 16);

    // التذييل
    int fy = logY + logH + 8;
    Mv(hOpen, 24, fy, 150, 40);
    Mv(hInstBtn, 24 + 150 + 4, fy, 150, 40);
    Mv(hVer, 24 + 308, fy + 10, cw - 308, 20);

    if (g_dwp) { EndDeferWindowPos(g_dwp); g_dwp = nullptr; }
    RedrawWindow(hMain, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_UPDATENOW);
}

// أزرار داخل كل صف: [تشغيل/إيقاف] [حذف]
static void RowBtnRects(const RECT& card, RECT& act, RECT& del) {
    int bs = S(26);
    del = RECT{card.right - S(12) - bs, card.top + S(29), card.right - S(12), card.top + S(29) + bs};
    act = RECT{del.left - S(6) - bs, del.top, del.left - S(6), del.bottom};
}

static WNDPROC g_oldList = nullptr;
// يعيد 0 لا شيء، 1 زر التشغيل/الإيقاف، 2 زر الحذف
static int RowHit(HWND h, POINT pt, int* id) {
    DWORD r = (DWORD)SendMessageW(h, LB_ITEMFROMPOINT, 0, MAKELPARAM(pt.x, pt.y));
    if (HIWORD(r) != 0) return 0;
    int idx = LOWORD(r);
    RECT rc;
    if (idx < 0 || idx >= (int)g_q.size() || SendMessageW(h, LB_GETITEMRECT, idx, (LPARAM)&rc) == LB_ERR) return 0;
    RECT card = rc, act, del;
    InflateRect(&card, -S(4), -S(3));
    RowBtnRects(card, act, del);
    *id = g_q[idx].id;
    if (PtInRect(&del, pt)) return 2;
    if (g_q[idx].st != ST_DONE && PtInRect(&act, pt)) return 1;
    return 0;
}
static LRESULT CALLBACK ListProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_LBUTTONDOWN || m == WM_LBUTTONDBLCLK) {
        POINT pt{(short)LOWORD(l), (short)HIWORD(l)};
        int id = 0, k = RowHit(h, pt, &id);
        if (k) { PostMessageW(hMain, WM_APP_ROW, id, k); return 0; }
    } else if (m == WM_SETCURSOR) {
        POINT pt;
        GetCursorPos(&pt);
        ScreenToClient(h, &pt);
        int id = 0;
        if (RowHit(h, pt, &id)) { SetCursor(LoadCursorW(nullptr, IDC_HAND)); return TRUE; }
    }
    return CallWindowProcW(g_oldList, h, m, w, l);
}

static void BuildUI() {
    hTitle = Mk(L"STATIC", L"yt-dlp Pro", SS_LEFT, 0, 0, 10, 10, 0, g_fTitle);
    hSpeed = Mk(L"STATIC", L"↓ 0 B/s     ↑ 0 B/s", SS_RIGHT, 0, 0, 10, 10, IDC_SPEED, g_fUI);
    hSet = Mk(L"BUTTON", L"الإعدادات", BS_OWNERDRAW, 0, 0, 10, 10, IDC_SET, g_fUI);
    hUpd = Mk(L"BUTTON", L"تحديث", BS_OWNERDRAW, 0, 0, 10, 10, IDC_UPD, g_fUI);

    hLblUrl = Mk(L"STATIC", L"رابط فيديو أو قائمة تشغيل", SS_LEFT, 0, 0, 10, 10, 0, g_fSmall);
    hUrl = Mk(L"EDIT", L"", ES_AUTOHSCROLL, 0, 0, 10, 10, IDC_URL, g_fUI);
    hPaste = Mk(L"BUTTON", L"لصق", BS_OWNERDRAW, 0, 0, 10, 10, IDC_PASTE, g_fUI);
    hAdd = Mk(L"BUTTON", L"+  إضافة للقائمة", BS_OWNERDRAW, 0, 0, 10, 10, IDC_ADD, g_fUI);

    hLblType = Mk(L"STATIC", L"النوع", SS_LEFT, 0, 0, 10, 10, 0, g_fSmall);
    hLblQ = Mk(L"STATIC", L"جودة الفيديو", SS_LEFT, 0, 0, 10, 10, 0, g_fSmall);
    hLblRange = Mk(L"STATIC", L"المقطع", SS_LEFT, 0, 0, 10, 10, 0, g_fSmall);
    hMode[0] = Mk(L"BUTTON", L"فيديو", BS_OWNERDRAW, 0, 0, 10, 10, IDC_MODE0, g_fUI);
    hMode[1] = Mk(L"BUTTON", L"موسيقى", BS_OWNERDRAW, 0, 0, 10, 10, IDC_MODE1, g_fUI);
    hSel = Mk(L"BUTTON", L"", BS_OWNERDRAW, 0, 0, 10, 10, IDC_SEL, g_fUI);
    hRng[0] = Mk(L"BUTTON", L"الفيديو كاملًا", BS_OWNERDRAW, 0, 0, 10, 10, IDC_RNG0, g_fUI);
    hRng[1] = Mk(L"BUTTON", L"مقتطف", BS_OWNERDRAW, 0, 0, 10, 10, IDC_RNG1, g_fUI);

    hPL = Mk(L"BUTTON", L"قائمة التشغيل كاملة", BS_OWNERDRAW, 0, 0, 10, 10, IDC_PL, g_fUI);
    hThumb = Mk(L"BUTTON", L"دمج الصورة المصغّرة", BS_OWNERDRAW, 0, 0, 10, 10, IDC_THUMB, g_fUI);
    hSubs = Mk(L"BUTTON", L"الكلمات / الترجمة", BS_OWNERDRAW, 0, 0, 10, 10, IDC_SUBS, g_fUI);

    hLblFrom = Mk(L"STATIC", L"من", SS_LEFT, 0, 0, 10, 10, 0, g_fUI);
    hFrom = Mk(L"EDIT", L"", ES_AUTOHSCROLL, 0, 0, 10, 10, IDC_FROM, g_fUI);
    hLblTo = Mk(L"STATIC", L"إلى", SS_LEFT, 0, 0, 10, 10, 0, g_fUI);
    hTo = Mk(L"EDIT", L"", ES_AUTOHSCROLL, 0, 0, 10, 10, IDC_TO, g_fUI);
    hLblHint = Mk(L"STATIC", L"مثال: 00:30 إلى 01:45 (اترك «إلى» فارغًا للنهاية)", SS_LEFT, 0, 0, 10, 10, 0, g_fSmall);

    hLblFolder = Mk(L"STATIC", L"مجلد الحفظ  (تُفصل الملفات تلقائيًا إلى Videos و Music)", SS_LEFT, 0, 0, 10, 10, 0, g_fSmall);
    hDir = Mk(L"EDIT", L"", ES_AUTOHSCROLL, 0, 0, 10, 10, IDC_DIR, g_fUI);
    hBrowse = Mk(L"BUTTON", L"استعراض", BS_OWNERDRAW, 0, 0, 10, 10, IDC_BROWSE, g_fUI);

    hLblQueue = Mk(L"STATIC", L"قائمة الانتظار", SS_LEFT, 0, 0, 10, 10, 0, g_fSmall);
    hCount = Mk(L"STATIC", L"", SS_RIGHT, 0, 0, 10, 10, IDC_COUNT, g_fSmall);
    hList = Mk(L"LISTBOX", L"", LBS_OWNERDRAWFIXED | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT | WS_VSCROLL, 0, 0, 10, 10, IDC_LIST, g_fUI);
    g_oldList = (WNDPROC)SetWindowLongPtrW(hList, GWLP_WNDPROC, (LONG_PTR)ListProc);
    hEmpty = Mk(L"STATIC", L"القائمة فارغة — الصق رابطًا ثم اضغط «إضافة للقائمة»", SS_CENTER, 0, 0, 10, 10, IDC_EMPTY, g_fUI);

    hGo = Mk(L"BUTTON", L"بدء / استئناف", BS_OWNERDRAW, 0, 0, 10, 10, IDC_GO, g_fUI);
    hPause = Mk(L"BUTTON", L"إيقاف مؤقت", BS_OWNERDRAW, 0, 0, 10, 10, IDC_PAUSE, g_fUI);
    hRemove = Mk(L"BUTTON", L"حذف المحدد", BS_OWNERDRAW, 0, 0, 10, 10, IDC_REMOVE, g_fUI);
    hClear = Mk(L"BUTTON", L"مسح المكتملة", BS_OWNERDRAW, 0, 0, 10, 10, IDC_CLEAR, g_fUI);

    hBar = Mk(L"STATIC", L"", SS_OWNERDRAW, 0, 0, 10, 10, IDC_BAR, g_fUI);
    hStatus = Mk(L"STATIC", L"جاهز.", SS_LEFT | SS_ENDELLIPSIS, 0, 0, 10, 10, IDC_STATUS, g_fUI);
    hLog = Mk(L"EDIT", L"", ES_MULTILINE | ES_READONLY | WS_VSCROLL | ES_AUTOVSCROLL, 0, 0, 10, 10, IDC_LOG, g_fMono);
    SendMessageW(hLog, EM_SETLIMITTEXT, 0, 0);

    hOpen = Mk(L"BUTTON", L"فتح مجلد التنزيل", BS_OWNERDRAW, 0, 0, 10, 10, IDC_OPEN, g_fUI);
    hInstBtn = Mk(L"BUTTON", IsInstalled() ? L"إزالة التثبيت" : L"تثبيت", BS_OWNERDRAW, 0, 0, 10, 10, IDC_INST, g_fUI);
    hVer = Mk(L"STATIC", L"", SS_RIGHT, 0, 0, 10, 10, IDC_VER, g_fSmall);
}

static void DrawListItem(const DRAWITEMSTRUCT* d) {
    if ((int)d->itemID < 0) return;
    Item* it = FindItem((int)d->itemData);
    HDC dc = d->hDC;
    RECT r = d->rcItem;
    FillRect(dc, &r, g_brPanel);
    if (!it) return;

    RECT card = r;
    InflateRect(&card, -S(4), -S(3));
    bool sel = (d->itemState & ODS_SELECTED) != 0;
    RR(dc, card, S(10), sel ? Blend(C_PANEL, C_ACC, 16) : Blend(C_PANEL, C_BG, 40), sel ? C_ACC : C_BORD);

    static const wchar_t* stText[] = {L"في الانتظار", L"جاري التحميل", L"مكتمل", L"فشل", L"متوقف مؤقتًا"};
    COLORREF stCol[] = {C_MUTED, C_ACC, C_GREEN, C_RED, C_AMBER};
    COLORREF col = stCol[it->st];

    // الصورة المصغّرة
    int tw = S(96), th = S(54);
    int tx = card.left + S(10), ty = (card.top + card.bottom - th) / 2;
    if (it->pic) {
        HDC mem = CreateCompatibleDC(dc);
        HGDIOBJ old = SelectObject(mem, (HBITMAP)it->pic.get());
        HRGN rg = CreateRoundRectRgn(tx, ty, tx + tw + 1, ty + th + 1, S(8), S(8));
        SelectClipRgn(dc, rg);
        BitBlt(dc, tx, ty, tw, th, mem, 0, 0, SRCCOPY);
        SelectClipRgn(dc, nullptr);
        DeleteObject(rg);
        SelectObject(mem, old);
        DeleteDC(mem);
    } else {
        RECT ph{tx, ty, tx + tw, ty + th};
        RR(dc, ph, S(8), C_BORD, NOCLR);
        POINT tri[3] = {{tx + tw / 2 - S(7), ty + th / 2 - S(9)}, {tx + tw / 2 - S(7), ty + th / 2 + S(9)},
                        {tx + tw / 2 + S(9), ty + th / 2}};
        HBRUSH pb = CreateSolidBrush(Blend(C_BORD, C_MUTED, 60));
        HGDIOBJ ob = SelectObject(dc, pb), op = SelectObject(dc, GetStockObject(NULL_PEN));
        Polygon(dc, tri, 3);
        SelectObject(dc, ob);
        SelectObject(dc, op);
        DeleteObject(pb);
    }

    RECT act, del;
    RowBtnRects(card, act, del);
    bool hasAct = it->st != ST_DONE;
    int left = tx + tw + S(14);
    int rightLimit = (hasAct ? act.left : del.left) - S(10);

    SetBkMode(dc, TRANSPARENT);
    SelectObject(dc, g_fSmall);
    RECT sr{card.right - S(130), card.top + S(8), card.right - S(12), card.top + S(28)};
    SetTextColor(dc, col);
    DrawTextW(dc, stText[it->st], -1, &sr, DT_RIGHT | DT_SINGLELINE | DT_VCENTER);

    SelectObject(dc, g_fUI);
    RECT tr{left, card.top + S(8), card.right - S(136), card.top + S(30)};
    SetTextColor(dc, C_TEXT);
    DrawTextW(dc, it->title.c_str(), -1, &tr, DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);

    SelectObject(dc, g_fSmall);
    std::wstring l2 = it->tag + (it->info.empty() ? std::wstring() : L"   " + it->info);
    RECT ir{left, card.top + S(31), rightLimit, card.top + S(49)};
    SetTextColor(dc, it->st == ST_FAIL ? C_RED : C_MUTED);
    DrawTextW(dc, l2.c_str(), -1, &ir, DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);

    // شريط تقدم مستقل لكل عملية + النسبة
    RECT tk{left, card.bottom - S(15), rightLimit - S(48), card.bottom - S(8)};
    RR(dc, tk, S(7), C_BORD, NOCLR);
    int w = (tk.right - tk.left) * it->prog / 1000;
    if (w >= S(7)) {
        RECT f = tk;
        f.right = tk.left + w;
        RR(dc, f, S(7), it->st == ST_DONE ? C_GREEN : (it->st == ST_PAUSED ? C_AMBER : (it->st == ST_FAIL ? C_RED : C_ACC)), NOCLR);
    }
    std::wstring pct = std::to_wstring(it->prog / 10) + L"%";
    RECT pr{tk.right + S(6), tk.top - S(5), rightLimit, tk.bottom + S(5)};
    SetTextColor(dc, C_TEXT);
    DrawTextW(dc, pct.c_str(), -1, &pr, DT_RIGHT | DT_SINGLELINE | DT_VCENTER);

    // أزرار الصف
    auto circle = [&](RECT b) { RR(dc, b, b.right - b.left, Blend(C_PANEL, C_BG, 20), C_BORD); };
    if (hasAct) {
        circle(act);
        int cx = (act.left + act.right) / 2, cy = (act.top + act.bottom) / 2;
        if (it->st == ST_RUN) {  // إيقاف مؤقت
            HBRUSH b = CreateSolidBrush(C_AMBER);
            RECT b1{cx - S(5), cy - S(6), cx - S(1), cy + S(6)}, b2{cx + S(1), cy - S(6), cx + S(5), cy + S(6)};
            FillRect(dc, &b1, b);
            FillRect(dc, &b2, b);
            DeleteObject(b);
        } else {  // تشغيل
            POINT tri[3] = {{cx - S(4), cy - S(7)}, {cx - S(4), cy + S(7)}, {cx + S(7), cy}};
            HBRUSH b = CreateSolidBrush(C_GREEN);
            HGDIOBJ ob = SelectObject(dc, b), op = SelectObject(dc, GetStockObject(NULL_PEN));
            Polygon(dc, tri, 3);
            SelectObject(dc, ob);
            SelectObject(dc, op);
            DeleteObject(b);
        }
    }
    circle(del);
    {
        int cx = (del.left + del.right) / 2, cy = (del.top + del.bottom) / 2;
        HPEN p = CreatePen(PS_SOLID, std::max(2, S(2)), C_RED);
        HGDIOBJ op = SelectObject(dc, p);
        MoveToEx(dc, cx - S(5), cy - S(5), nullptr);
        LineTo(dc, cx + S(6), cy + S(6));
        MoveToEx(dc, cx + S(5), cy - S(5), nullptr);
        LineTo(dc, cx - S(6), cy + S(6));
        SelectObject(dc, op);
        DeleteObject(p);
    }
}

static void DrawBar(const DRAWITEMSTRUCT* d) {
    RECT r = d->rcItem;
    FillRect(d->hDC, &r, g_brBg);
    int h = r.bottom - r.top;
    RR(d->hDC, r, h, C_PANEL, C_BORD);
    int p = OverallProg();
    int w = (r.right - r.left) * p / 1000;
    if (w >= h) {
        RECT f = r;
        f.right = r.left + w;
        RR(d->hDC, f, h, p >= 1000 ? C_GREEN : C_ACC, NOCLR);
    }
}

static void OpenSettings() {
    Dlg d;
    d.kind = DK_SETTINGS;
    d.ss = {g_theme, g_limit, g_conn, g_par, g_vq, g_aq, g_codec, g_cookies, g_auto, g_saveThumb, g_beep, g_bg};
    if (ShowDialog(d, hMain, 580, 686, L"الإعدادات") == 1) {
        bool themeChanged = d.ss.theme != g_theme;
        g_theme = d.ss.theme; g_limit = d.ss.limit; g_conn = d.ss.conn; g_par = d.ss.par;
        g_vq = d.ss.vq; g_aq = d.ss.aq; g_codec = d.ss.codec; g_cookies = d.ss.cookies;
        g_auto = d.ss.autoUpd; g_saveThumb = d.ss.saveThumb; g_beep = d.ss.beep; g_bg = d.ss.bg;
        SaveSettings();
        ApplyModeUI();
        if (themeChanged) ApplyThemeEverywhere();
        SetStatus(L"تم حفظ الإعدادات.");
    }
}

static void ApplyThemeEverywhere() {
    ApplyTheme();
    ApplyTitleBar(hMain);
    RedrawWindow(hMain, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_UPDATENOW);
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        hMain = hwnd;
        BuildUI();
        SendMessageW(hwnd, WM_SETICON, ICON_BIG, (LPARAM)g_hIcon);
        SendMessageW(hwnd, WM_SETICON, ICON_SMALL, (LPARAM)g_hIcon);

        std::wstring defDir = SpecialDir(CSIDL_PROFILE) + L"\\Downloads\\YtDlpPro";
        wchar_t buf[MAX_PATH];
        GetPrivateProfileStringW(L"app", L"dir", defDir.c_str(), buf, MAX_PATH, g_ini.c_str());
        SetWindowTextW(hDir, buf);
        ApplyModeUI();
        Relayout();

        AppendLog(L"مجلد البرنامج: " + g_appDir);
        PasteClipboard(true);
        RefreshList();
        SetTimer(hwnd, 1, 1000, nullptr);
        StartMaintain(g_auto);
        return 0;
    }
    case WM_SIZE:
        if (wp != SIZE_MINIMIZED) Relayout();
        else if (g_bg && !g_quitting) HideToTray();
        return 0;
    case WM_GETMINMAXINFO: {
        auto* mm = (MINMAXINFO*)lp;
        RECT r{0, 0, S(760), S(740)};
        AdjustWindowRect(&r, (DWORD)GetWindowLongPtrW(hwnd, GWL_STYLE), FALSE);
        mm->ptMinTrackSize.x = r.right - r.left;
        mm->ptMinTrackSize.y = r.bottom - r.top;
        return 0;
    }
    case WM_TIMER:
        if (wp == 1) PollNet();
        return 0;
    case WM_ERASEBKGND: {
        RECT r;
        GetClientRect(hwnd, &r);
        FillRect((HDC)wp, &r, g_brBg);
        return 1;
    }
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        for (int i = 0; i < g_npan; i++) RR(dc, g_pan[i], S(10), C_PANEL, C_BORD);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_MEASUREITEM: {
        auto* m = (MEASUREITEMSTRUCT*)lp;
        if (MenuMeasure(m)) return TRUE;
        if (m->CtlID == IDC_LIST) m->itemHeight = S(72);
        return TRUE;
    }
    case WM_CTLCOLORLISTBOX:
        SetBkColor((HDC)wp, C_PANEL);
        SetTextColor((HDC)wp, C_TEXT);
        return (LRESULT)g_brPanel;
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORSTATIC: {
        HDC dc = (HDC)wp;
        HWND h = (HWND)lp;
        bool inPanel = (h == hUrl || h == hDir || h == hLog || h == hEmpty || h == hFrom || h == hTo);
        SetBkColor(dc, inPanel ? C_PANEL : C_BG);
        COLORREF fg = C_MUTED;
        if (h == hUrl || h == hDir || h == hLog || h == hFrom || h == hTo || h == hTitle || h == hStatus || h == hLblFrom ||
            h == hLblTo)
            fg = C_TEXT;
        if (h == hSpeed) fg = C_ACC;
        SetTextColor(dc, fg);
        return (LRESULT)(inPanel ? g_brPanel : g_brBg);
    }
    case WM_DRAWITEM: {
        auto* d = (DRAWITEMSTRUCT*)lp;
        if (MenuDraw(d)) return TRUE;
        int id = (int)d->CtlID;
        switch (id) {
        case IDC_LIST: DrawListItem(d); break;
        case IDC_BAR: DrawBar(d); break;
        case IDC_SEL: DrawSelect(d); break;
        case IDC_PL: DrawCheck(d, g_pl); break;
        case IDC_THUMB: DrawCheck(d, g_thumb); break;
        case IDC_SUBS: DrawCheck(d, g_subs); break;
        case IDC_GO:
        case IDC_ADD: DrawBtn(d, C_ACC, RGB(255, 255, 255), NOCLR, C_ACC); break;
        case IDC_PAUSE: DrawBtn(d, C_PANEL, C_AMBER, C_BORD, C_AMBER); break;
        case IDC_REMOVE: DrawBtn(d, C_PANEL, C_RED, C_BORD, C_RED); break;
        case IDC_MODE0:
        case IDC_MODE1: {
            bool sel = (id - IDC_MODE0) == g_mode;
            DrawBtn(d, sel ? C_ACC : C_PANEL, sel ? RGB(255, 255, 255) : C_TEXT, sel ? NOCLR : C_BORD, C_ACC);
            break;
        }
        case IDC_RNG0:
        case IDC_RNG1: {
            bool sel = (id - IDC_RNG0) == (g_clip ? 1 : 0);
            DrawBtn(d, sel ? Blend(C_PANEL, C_ACC, 55) : C_PANEL, sel ? RGB(255, 255, 255) : C_TEXT, sel ? C_ACC : C_BORD, C_ACC);
            break;
        }
        default: DrawBtn(d, C_PANEL, C_TEXT, C_BORD, C_ACC); break;
        }
        return TRUE;
    }
    case WM_COMMAND: {
        int id = LOWORD(wp), code = HIWORD(wp);
        if (id == IDC_LIST) {
            if (code == LBN_SELCHANGE) UpdateButtons();
            return 0;
        }
        switch (id) {
        case IDC_MODE0:
        case IDC_MODE1: g_mode = id - IDC_MODE0; ApplyModeUI(); SaveSettings(); break;
        case IDC_SEL: {
            auto opts = QualityOpts();
            int r = ShowSelect(hwnd, hSel, opts, g_mode == 0 ? g_vq : g_aq);
            if (r >= 0) { (g_mode == 0 ? g_vq : g_aq) = r; ApplyModeUI(); SaveSettings(); }
            break;
        }
        case IDC_RNG0:
        case IDC_RNG1:
            g_clip = (id == IDC_RNG1);
            InvalidateRect(hRng[0], nullptr, FALSE);
            InvalidateRect(hRng[1], nullptr, FALSE);
            Relayout();
            break;
        case IDC_PL: g_pl = !g_pl; InvalidateRect(hPL, nullptr, FALSE); SaveSettings(); break;
        case IDC_THUMB: g_thumb = !g_thumb; InvalidateRect(hThumb, nullptr, FALSE); SaveSettings(); break;
        case IDC_SUBS: g_subs = !g_subs; InvalidateRect(hSubs, nullptr, FALSE); SaveSettings(); break;
        case IDC_PASTE: PasteClipboard(false); break;
        case IDC_ADD: AddFromEdit(); break;
        case IDC_GO: StartQueue(); break;
        case IDC_PAUSE: PauseAll(); break;
        case IDC_REMOVE: RemoveSelected(); break;
        case IDC_CLEAR: ClearDone(); break;
        case IDC_BROWSE: BrowseFolder(); break;
        case IDC_OPEN: OpenFolder(); break;
        case IDC_UPD: StartMaintain(true); break;
        case IDC_SET: OpenSettings(); break;
        case IDC_INST:
            if (IsInstalled()) {
                std::wstring un = g_appDir + L"\\Uninstall.exe";
                if (FileExists(un)) ShellExecuteW(hwnd, L"open", un.c_str(), nullptr, g_appDir.c_str(), SW_SHOWNORMAL);
                else if (RunningCount() == 0 && DoUninstall(hwnd)) DestroyWindow(hwnd);
            } else if (ShowInstaller(hwnd) == 1) {
                DestroyWindow(hwnd);
            }
            break;
        }
        return 0;
    }
    case WM_APP_LOG: { auto* s = (std::wstring*)lp; AppendLog(*s); delete s; return 0; }
    case WM_APP_STATUS: { auto* s = (std::wstring*)lp; SetStatus(*s); delete s; return 0; }
    case WM_APP_VER: { auto* s = (std::wstring*)lp; SetWindowTextW(hVer, s->c_str()); delete s; return 0; }
    case WM_APP_PROG:
        if (Item* it = FindItem((int)wp)) { it->prog = (int)lp; InvalidateItem(it->id); }
        InvalidateRect(hBar, nullptr, FALSE);
        return 0;
    case WM_APP_TITLE: {
        auto* s = (std::wstring*)lp;
        if (Item* it = FindItem((int)wp)) { it->title = *s; InvalidateItem(it->id); }
        delete s;
        return 0;
    }
    case WM_APP_INFO: {
        auto* s = (std::wstring*)lp;
        if (Item* it = FindItem((int)wp)) { it->info = *s; InvalidateItem(it->id); }
        delete s;
        return 0;
    }
    case WM_APP_ROW: {
        int id = (int)wp;
        Item* it = FindItem(id);
        if (!it) return 0;
        if (lp == 2) {  // حذف / إلغاء
            if (it->st == ST_RUN) {
                it->stop = 2;
                KillJob(it->job);
                SetStatus(L"جاري إلغاء العنصر...");
            } else {
                g_q.erase(g_q.begin() + IndexOf(id));
                RefreshList();
            }
        } else if (it->st == ST_RUN) {  // إيقاف مؤقت لهذا التنزيل فقط
            it->hold = true;
            it->stop = 1;
            KillJob(it->job);
            SetStatus(L"جاري الإيقاف المؤقت...");
        } else if (it->st == ST_WAIT || it->st == ST_PAUSED || it->st == ST_FAIL) {  // ابدأ هذا التنزيل الآن
            if (g_maint) { SetStatus(L"انتظر انتهاء تجهيز الأدوات ثم أعد المحاولة."); return 0; }
            it->hold = false;
            if (it->st == ST_FAIL) { it->st = ST_WAIT; it->prog = 0; }
            StartItem(*it);
            SetStatus(L"بدأ التنزيل.");
            RefreshList();
        }
        return 0;
    }
    case WM_APP_ERR: {
        auto* e = (std::wstring*)lp;
        if (Item* it = FindItem((int)wp)) it->err = *e;
        delete e;
        return 0;
    }
    case WM_APP_META: {
        Meta* m = (Meta*)lp;
        if (g_metaRunning > 0) g_metaRunning--;
        if (Item* it = FindItem(m->id)) {
            it->meta = m->ok ? 2 : 3;
            if (m->ok) {
                if (!it->pl && it->title == it->url && !m->title.empty()) it->title = m->title;
                if (!m->jpg.empty()) {
                    if (HBITMAP bmp = LoadThumb(m->jpg))
                        it->pic = std::shared_ptr<void>(bmp, [](void* p) { DeleteObject((HBITMAP)p); });
                }
            }
            InvalidateItem(it->id);
        }
        if (!m->jpg.empty()) DeleteFileW(m->jpg.c_str());
        delete m;
        MetaPump();
        return 0;
    }
    case WM_APP_ITEMDONE: {
        int id = (int)wp;
        DWORD rc = (DWORD)lp;
        int idx = IndexOf(id);
        if (idx >= 0) {
            Item& it = g_q[idx];
            int reason = it.stop;
            it.stop = 0;
            it.job.reset();
            if (reason == 2) {
                g_q.erase(g_q.begin() + idx);
                AppendLog(L"--- أُلغي العنصر وحُذف من القائمة.");
            } else if (rc == 0) {
                it.st = ST_DONE;
                it.prog = 1000;
                it.info = L"اكتمل التحميل";
                AppendLog(L"--- اكتمل: " + it.title);
            } else if (reason == 1) {
                it.st = ST_PAUSED;
                it.info = L"متوقف — سيُكمل من حيث توقف";
            } else {
                it.st = ST_FAIL;
                it.info = it.err.empty() ? (L"فشل (رمز " + std::to_wstring((int)rc) + L") — راجع السجل") : it.err;
                AppendLog(L"--- فشل: " + it.url);
            }
        }
        RefreshList();
        if (g_active) Pump();
        else if (RunningCount() == 0) {
            bool anyPaused = false;
            for (auto& i : g_q) if (i.st == ST_PAUSED) anyPaused = true;
            SetStatus(anyPaused ? L"تم الإيقاف المؤقت. اضغط «بدء / استئناف» للمتابعة." : L"انتهت التنزيلات.");
        }
        return 0;
    }
    case WM_APP_DONE: {
        g_maint = false;
        for (auto& it : g_q) if (it.meta == 3) it.meta = 0;
        MetaPump();
        UpdateButtons();
        SetStatus(wp == 0 ? L"جاهز." : L"انتهت العملية مع أخطاء — راجع السجل.");
        if (lp == 2 && !g_pendingTools.empty()) {  // الأداة التالية في الطابور
            int k = g_pendingTools.front();
            g_pendingTools.erase(g_pendingTools.begin());
            StartTool(k);
        }
        return 0;
    }
    case WM_APP_ASKFF: {  // wp: 1 = ffmpeg ناقص، 2 = Deno ناقص
        if (g_askedFf) return 0;
        g_askedFf = true;
        if (wp & 1) {
            int r = MessageBoxW(hwnd,
                                L"ffmpeg غير موجود. هو مطلوب لدمج الفيديو مع الصوت وتحويل الموسيقى ودمج الصورة.\n\n"
                                L"هل تريد تنزيله الآن تلقائيًا (حوالي 80 ميغابايت)؟",
                                L"ffmpeg", MB_YESNO | MB_ICONQUESTION);
            if (r == IDYES) g_pendingTools.push_back(0);
        }
        if ((wp & 2) && GetPrivateProfileIntW(L"app", L"nojs", 0, g_ini.c_str()) == 0) {
            int r = MessageBoxW(hwnd,
                                L"لتنزيل فيديوهات يوتيوب بكل الجودات يحتاج yt-dlp إلى محرك جافاسكربت اسمه Deno.\n\n"
                                L"هل تريد تنزيله الآن تلقائيًا (حوالي 45 ميغابايت)؟",
                                L"Deno", MB_YESNO | MB_ICONQUESTION);
            if (r == IDYES) g_pendingTools.push_back(2);
            else WritePrivateProfileStringW(L"app", L"nojs", L"1", g_ini.c_str());
        }
        if (!g_pendingTools.empty() && !g_maint) {
            int k = g_pendingTools.front();
            g_pendingTools.erase(g_pendingTools.begin());
            StartTool(k);
        }
        return 0;
    }
    case WM_TRAY:
        if (lp == WM_LBUTTONUP || lp == WM_LBUTTONDBLCLK) {
            ShowFromTray();
        } else if (lp == WM_RBUTTONUP || lp == WM_CONTEXTMENU) {
            POINT pt;
            GetCursorPos(&pt);
            std::vector<std::wstring> o = {L"فتح النافذة", L"إيقاف مؤقت للتنزيلات", L"بدء / استئناف", L"خروج"};
            int r = ShowSelectAt(hwnd, pt.x, pt.y, S(230), o, -1, TPM_RIGHTALIGN | TPM_BOTTOMALIGN);
            if (r == 0) ShowFromTray();
            else if (r == 1) PauseAll();
            else if (r == 2) StartQueue();
            else if (r == 3) { g_quitting = true; SendMessageW(hwnd, WM_CLOSE, 0, 0); }
        }
        return 0;
    case WM_APP_SHOW:
        ShowFromTray();
        return 0;
    case WM_APP_QUIT:
        g_quitting = true;
        DestroyWindow(hwnd);
        return 0;
    case WM_CLOSE:
        if (g_bg && !g_quitting) { HideToTray(); return 0; }
        if (RunningCount() > 0 &&
            MessageBoxW(hwnd, L"هناك تحميل جارٍ. هل تريد الخروج وإيقافه؟", L"yt-dlp Pro", MB_YESNO | MB_ICONQUESTION) != IDYES) {
            g_quitting = false;
            return 0;
        }
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        TrayRemove();
        KillTimer(hwnd, 1);
        SaveSettings();
        for (auto& it : g_q) KillJob(it.job);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int nShow) {
    SetProcessDPIAware();
    HDC sdc = GetDC(nullptr);
    g_dpi = GetDeviceCaps(sdc, LOGPIXELSX);
    ReleaseDC(nullptr, sdc);
    RECT wa{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    while (g_dpi > 72 && S(800) + S(60) > (wa.bottom - wa.top)) g_dpi -= 4;  // ملاءمة الشاشات الصغيرة

    OleInitialize(nullptr);
    InitPaths();

    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    bool uninstall = false;
    for (int i = 1; argv && i < argc; i++) if (_wcsicmp(argv[i], L"/uninstall") == 0) uninstall = true;
    if (argv) LocalFree(argv);

    LoadSettings();
    ApplyTheme();
    g_fUI = CreateFontW(-S(15), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g_fSmall = CreateFontW(-S(13), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g_fTitle = CreateFontW(-S(26), 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g_fMono = CreateFontW(-S(13), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Consolas");
    g_hIcon = MakeAppIcon();

    if (uninstall) { DoUninstall(nullptr); OleUninitialize(); return 0; }

    // 1) الشروط والأحكام (مرة واحدة)
    if (!ShowTermsIfNeeded()) { OleUninitialize(); return 0; }

    // 2) نافذة التثبيت عند أول تشغيل
    if (!g_regInstalled && !IsInstalled() && GetPrivateProfileIntW(L"app", L"skipinstall", 0, g_ini.c_str()) == 0) {
        int r = ShowInstaller(nullptr);
        if (r == 1) { OleUninitialize(); return 0; }
        if (r == 0) { OleUninitialize(); return 0; }
        if (r == 2) WritePrivateProfileStringW(L"app", L"skipinstall", L"1", g_ini.c_str());
    }

    HANDLE mtx = CreateMutexW(nullptr, TRUE, L"YtDlpPro_SingleInstance");
    if (mtx && GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND ex = FindWindowW(L"YtDlpProWnd", nullptr);
        if (ex) PostMessageW(ex, WM_APP_SHOW, 0, 0);
        OleUninitialize();
        return 0;
    }

    WNDCLASSW wc{};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = g_hIcon;
    wc.lpszClassName = L"YtDlpProWnd";
    RegisterClassW(&wc);

    RECT r{0, 0, S(800), S(780)};
    DWORD style = WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN;
    AdjustWindowRect(&r, style, FALSE);
    HWND w = CreateWindowExW(0, wc.lpszClassName, L"yt-dlp Pro", style, CW_USEDEFAULT, CW_USEDEFAULT,
                             r.right - r.left, r.bottom - r.top, nullptr, nullptr, hInst, nullptr);
    ApplyTitleBar(w);
    ShowWindow(w, nShow);

    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0)) {
        if (m.message == WM_KEYDOWN) {
            if (m.wParam == VK_RETURN && m.hwnd == hUrl) { AddFromEdit(); continue; }
            if (m.wParam == VK_DELETE && m.hwnd == hList) { RemoveSelected(); continue; }
            if (m.wParam == 'A' && (GetKeyState(VK_CONTROL) & 0x8000) &&
                (m.hwnd == hUrl || m.hwnd == hDir || m.hwnd == hLog || m.hwnd == hFrom || m.hwnd == hTo)) {
                SendMessageW(m.hwnd, EM_SETSEL, 0, -1);
                continue;
            }
        }
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    OleUninitialize();
    return 0;
}
