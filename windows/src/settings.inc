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
        // مجلد خاص بالمستخدم: لا يستطيع غيره استبدال الملفات التنفيذية فيه
        g_appDir = SpecialDir(CSIDL_LOCAL_APPDATA) + L"\\YtDlpApp";
    }
    MakeDirs(g_appDir + L"\\bin");
    if (!g_regInstalled) {  // ترحيل الإعدادات من المجلد القديم (لا ننسخ أي ملف تنفيذي)
        wchar_t sd[32] = L"C:";
        GetEnvironmentVariableW(L"SystemDrive", sd, 32);
        std::wstring old = std::wstring(sd) + L"\\YtDlpApp\\";
        for (const wchar_t* f : {L"settings.ini", L"cookies.txt"})
            CopyFileW((old + f).c_str(), (g_appDir + L"\\" + f).c_str(), TRUE);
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
