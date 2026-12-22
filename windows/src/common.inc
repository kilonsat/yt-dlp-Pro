// ------------------------- ألوان (تتغير مع الثيم) -------------------------
static const COLORREF NOCLR = 0xFFFFFFFF;
static COLORREF C_BG, C_PANEL, C_BORD, C_TEXT, C_MUTED, C_ACC, C_RED, C_GREEN, C_AMBER;
static HBRUSH g_brBg = nullptr, g_brPanel = nullptr;

static const wchar_t* kBuild = L"" __DATE__ " " __TIME__;
static const wchar_t* kYtUrl = L"https://github.com/yt-dlp/yt-dlp/releases/latest/download/yt-dlp.exe";
static const wchar_t* kFfUrl = L"https://www.gyan.dev/ffmpeg/builds/ffmpeg-release-essentials.zip";
static const wchar_t* kYtSumUrl = L"https://github.com/yt-dlp/yt-dlp/releases/latest/download/SHA2-256SUMS";
static const char* kAriaSha = "67d015301eef0b612191212d564c5bb0a14b5b9c4796b76454276a4d28d9b288";  // 1.37.0 win64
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
#define WM_APP_FILE     (WM_APP + 12) // wp=id, lp=wstring* (مسار الملف الناتج)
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
    std::wstring file;          // مسار الملف الناتج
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
