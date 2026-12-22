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

// المسار الكامل لأداة من System32، حتى لا يُشغَّل ملف بالاسم نفسه من مجلد آخر
static std::wstring SysExe(const wchar_t* name) {
    wchar_t d[MAX_PATH] = L"";
    GetSystemDirectoryW(d, MAX_PATH);
    return L"\"" + std::wstring(d) + L"\\" + name + L"\"";
}

static std::string Sha256File(const std::wstring& path) {
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return "";
    BCRYPT_ALG_HANDLE alg = nullptr;
    BCRYPT_HASH_HANDLE h = nullptr;
    unsigned char md[32];
    std::vector<unsigned char> buf(1 << 16);
    bool ok = BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) == 0 &&
              BCryptCreateHash(alg, &h, nullptr, 0, nullptr, 0, 0) == 0;
    DWORD got = 0;
    while (ok) {
        if (!ReadFile(f, buf.data(), (DWORD)buf.size(), &got, nullptr)) ok = false;
        else if (got == 0) break;
        else ok = BCryptHashData(h, buf.data(), got, 0) == 0;
    }
    ok = ok && BCryptFinishHash(h, md, sizeof(md), 0) == 0;
    if (h) BCryptDestroyHash(h);
    if (alg) BCryptCloseAlgorithmProvider(alg, 0);
    CloseHandle(f);
    if (!ok) return "";
    std::string hex;
    for (unsigned char c : md) { hex += "0123456789abcdef"[c >> 4]; hex += "0123456789abcdef"[c & 15]; }
    return hex;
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

    cmd += FormatArgs(j.mode, j.q, j.codec, j.subs);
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
    std::wstring pathFile = g_appDir + L"\\thumbs\\" + std::to_wstring(j.id) + L".path";
    MakeDirs(g_appDir + L"\\thumbs");
    DeleteFileW(pathFile.c_str());
    cmd += L" --print-to-file \"after_move:filepath\" \"" + pathFile + L"\"";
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
        int pct = 0;
        std::string info;
        if (ParseAria(s, pct, info)) {
            PostMessageW(hMain, WM_APP_PROG, j.id, ((curIdx - 1) * 1000 + pct * 10) / total);
            PostStr(hMain, WM_APP_INFO, j.id, prefix + Utf8ToW(info));
            return;
        }
        const char* d = strstr(s.c_str(), "Destination: ");
        if (d && s[0] == '[' && !j.pl) PostStr(hMain, WM_APP_TITLE, j.id, Utf8ToW(TitleFromPath(d + 13)));
        LogLine(s);
    };

    DWORD rc = RunProcess(cmd, onLine, j.job);
    if (rc == (DWORD)-1) LogW(L"تعذر تشغيل yt-dlp.exe.");
    else if (rc != 0 && !lastErr.empty()) PostStr(hMain, WM_APP_ERR, j.id, FriendlyError(lastErr));
    std::string out;  // آخر سطر = آخر ملف اكتمل
    HANDLE pf = CreateFileW(pathFile.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (pf != INVALID_HANDLE_VALUE) {
        char buf[4096];
        DWORD got = 0;
        std::string all;
        while (ReadFile(pf, buf, sizeof(buf), &got, nullptr) && got) all.append(buf, got);
        CloseHandle(pf);
        while (!all.empty() && (all.back() == '\n' || all.back() == '\r')) all.pop_back();
        out = all.substr(all.find_last_of('\n') + 1);
        DeleteFileW(pathFile.c_str());
    }
    if (!out.empty()) PostStr(hMain, WM_APP_FILE, j.id, Utf8ToW(out));
    PostMessageW(hMain, WM_APP_ITEMDONE, j.id, (LPARAM)rc);
}
