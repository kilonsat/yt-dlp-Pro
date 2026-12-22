// ------------------------- خيوط الصيانة والأدوات -------------------------
// ينزّل الملف ويتحقق من بصمته، ويحذفه إن لم تتطابق أو تعذر التحقق
static bool DownloadVerified(const std::wstring& url, const std::wstring& dst, const std::wstring& sumUrl,
                             const std::string& sumName, std::string expected) {
    std::wstring curl = SysExe(L"curl.exe") + L" -L --fail --silent --show-error -o \"";
    if (RunProcess(curl + dst + L"\" " + url, LogLine, nullptr) != 0) { DeleteFileW(dst.c_str()); return false; }
    if (expected.empty()) {
        std::wstring sums = dst + L".sha256";
        RunProcess(curl + sums + L"\" " + sumUrl, LogLine, nullptr);
        HANDLE f = CreateFileW(sums.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        if (f != INVALID_HANDLE_VALUE) {
            char b[16384];
            DWORD got = 0;
            if (ReadFile(f, b, sizeof(b), &got, nullptr)) {
                std::string line;
                for (DWORD i = 0; i <= got && expected.empty(); i++) {
                    if (i == got || b[i] == '\n') { expected = FindHash(line, sumName); line.clear(); }
                    else line += b[i];
                }
            }
            CloseHandle(f);
        }
        DeleteFileW(sums.c_str());
    }
    if (!expected.empty() && Sha256File(dst) == expected) return true;
    LogW(L"فشل التحقق من سلامة الملف (SHA-256)، تم حذفه.");
    DeleteFileW(dst.c_str());
    return false;
}

static bool DownloadYtDlp(const std::wstring& dst) {
    return DownloadVerified(kYtUrl, dst, kYtSumUrl, "yt-dlp.exe", "");
}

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
        bool got = DownloadYtDlp(tmp);
        if (got && MoveFileExW(tmp.c_str(), yt.c_str(), MOVEFILE_REPLACE_EXISTING)) {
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
        bool got = DownloadYtDlp(tmp);
        if (got) {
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
    const wchar_t* url = kind == 0 ? kFfUrl : (kind == 1 ? kAriaUrl : kDenoUrl);
    std::wstring sumUrl = std::wstring(url) + (kind == 0 ? L".sha256" : L".sha256sum");
    bool got = DownloadVerified(url, zip, sumUrl, "", kind == 1 ? kAriaSha : "");
    bool ok = false;
    if (got) {
        PostStr(hMain, WM_APP_STATUS, 0, L"جاري فك ضغط " + name + L" ...");
        MakeDirs(tmp);
        std::wstring rel = kind == 0 ? L"bin\\ffmpeg.exe" : (kind == 1 ? L"aria2c.exe" : L"deno.exe");
        std::wstring pat = kind == 0 ? L" \"*/bin/ffmpeg.exe\" \"*/bin/ffprobe.exe\"" : (kind == 1 ? L" \"*/aria2c.exe\"" : L" \"deno.exe\"");
        RunProcess(SysExe(L"tar.exe") + L" -xf \"" + zip + L"\" -C \"" + tmp + L"\"" + pat, LogLine, nullptr);
        std::wstring f = FindSubFile(tmp, rel);
        if (f.empty()) {
            RunProcess(SysExe(L"tar.exe") + L" -xf \"" + zip + L"\" -C \"" + tmp + L"\"", LogLine, nullptr);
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
    RunProcess(SysExe(L"cmd.exe") + L" /c rmdir /s /q \"" + tmp + L"\"", LogLine, nullptr);
    PostMessageW(hMain, WM_APP_DONE, ok ? 0 : 1, 2);
}
