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

static void SaveQueue();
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
    SaveQueue();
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

// ------------------------- حفظ القائمة والسجل -------------------------
static bool g_queueLoaded = false;  // لا نكتب فوق الملف قبل قراءته
static std::set<std::wstring> g_history;

static std::string WToUtf8(const std::wstring& w) {
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, 0);
    if (n) WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], n, nullptr, nullptr);
    return s;
}

static std::vector<std::string> ReadLines(const std::wstring& path) {
    std::vector<std::string> out;
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return out;
    std::string all;
    char b[4096];
    DWORD got = 0;
    while (ReadFile(f, b, sizeof(b), &got, nullptr) && got) all.append(b, got);
    CloseHandle(f);
    std::string line;
    for (char c : all + "\n") {
        if (c == '\n' || c == '\r') { if (!line.empty()) out.push_back(line); line.clear(); }
        else line += c;
    }
    return out;
}

static void SaveQueue() {
    if (!g_queueLoaded) return;
    std::string data;
    for (const auto& it : g_q) {
        std::wstring l = std::to_wstring(it.id);
        for (const std::wstring& v : {it.url, it.title, it.from, it.to, it.file}) l += L"\t" + Field(v);
        for (int v : {it.mode, it.q, (int)it.pl, (int)it.clip, (int)it.thumb, (int)it.subs, (int)it.st, it.prog, (int)it.hold})
            l += L"\t" + std::to_wstring(v);
        data += WToUtf8(l) + "\n";
    }
    std::wstring path = g_appDir + L"\\queue.tsv", tmp = path + L".tmp";
    HANDLE f = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return;
    DWORD w = 0;
    bool ok = WriteFile(f, data.data(), (DWORD)data.size(), &w, nullptr) && w == data.size();
    CloseHandle(f);
    if (ok) MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING);
}

static void LoadQueue() {
    for (const auto& l : ReadLines(g_appDir + L"\\history.txt")) g_history.insert(Utf8ToW(l));
    for (const auto& line : ReadLines(g_appDir + L"\\queue.tsv")) {
        std::vector<std::string> p(1);
        for (char c : line) { if (c == '\t') p.emplace_back(); else p.back() += c; }
        if (p.size() != 15) continue;
        auto N = [&](int i) { return atoi(p[i].c_str()); };
        Item it;
        it.id = N(0);
        it.url = Utf8ToW(p[1]);
        it.title = Utf8ToW(p[2]);
        it.from = Utf8ToW(p[3]);
        it.to = Utf8ToW(p[4]);
        it.file = Utf8ToW(p[5]);
        // الرابط يدخل في سطر الأوامر، فنرفض ما يكسر علامات الاقتباس
        if (it.id <= 0 || it.url.empty() || it.url.find(L'"') != std::wstring::npos || !ValidTime(it.from) || !ValidTime(it.to))
            continue;
        it.mode = std::clamp(N(6), 0, 1);
        it.q = std::clamp(N(7), 0, it.mode == 0 ? 3 : 2);
        it.pl = N(8) != 0;
        it.clip = N(9) != 0;
        it.thumb = N(10) != 0;
        it.subs = N(11) != 0;
        it.st = (State)std::clamp(N(12), 0, (int)ST_PAUSED);
        it.prog = std::clamp(N(13), 0, 1000);
        it.hold = N(14) != 0;
        if (it.st == ST_RUN) it.st = ST_PAUSED;
        if (it.st == ST_DONE) it.info = L"اكتمل التحميل — انقر مرتين لفتح مكانه";
        else if (it.st == ST_PAUSED) it.info = L"متوقف — سيُكمل من حيث توقف";
        else if (it.st == ST_FAIL) it.info = L"فشل — اضغط «بدء» لإعادة المحاولة";
        it.tag = TagFor(it);
        if (HBITMAP bmp = LoadThumb(g_appDir + L"\\thumbs\\" + std::to_wstring(it.id) + L".jpg")) {
            it.pic = std::shared_ptr<void>(bmp, [](void* x) { DeleteObject((HBITMAP)x); });
            it.meta = 2;
        } else if (it.st == ST_DONE) it.meta = 2;
        g_nextId = std::max(g_nextId, it.id + 1);
        g_q.push_back(it);
    }
    g_queueLoaded = true;

    std::wstring dir = g_appDir + L"\\thumbs\\";  // حذف صور العناصر التي لم تعد في القائمة
    WIN32_FIND_DATAW fd;
    HANDLE fh = FindFirstFileW((dir + L"*.jpg").c_str(), &fd);
    if (fh == INVALID_HANDLE_VALUE) return;
    do {
        int id = _wtoi(fd.cFileName);
        bool used = false;
        for (const auto& it : g_q) used = used || it.id == id;
        if (!used) DeleteFileW((dir + fd.cFileName).c_str());
    } while (FindNextFileW(fh, &fd));
    FindClose(fh);
}

static void AddHistory(const std::wstring& url) {
    if (!g_history.insert(url).second) return;
    std::string l = WToUtf8(Field(url)) + "\n";
    HANDLE f = CreateFileW((g_appDir + L"\\history.txt").c_str(), FILE_APPEND_DATA, FILE_SHARE_READ, nullptr, OPEN_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return;
    DWORD w = 0;
    WriteFile(f, l.data(), (DWORD)l.size(), &w, nullptr);
    CloseHandle(f);
}

static std::wstring QueueSummary() {
    int done = 0, fail = 0;
    for (const auto& i : g_q) { done += i.st == ST_DONE; fail += i.st == ST_FAIL; }
    std::wstring s = L"انتهت القائمة: نجح " + std::to_wstring(done);
    if (fail) s += L"، فشل " + std::to_wstring(fail) + L" — اضغط «بدء» لإعادة الفاشل";
    return s;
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
    DeleteFileW(jpg.c_str());  // صورة قديمة لعنصر حمل الرقم نفسه
    DWORD rc = RunProcess(cmd, [&](const std::string& l) { if (!l.empty()) out.push_back(l); }, nullptr);
    if (rc == 0 && out.size() >= 2) {
        std::wstring title = Utf8ToW(out[out.size() - 2]);
        std::wstring turl = Trim(Utf8ToW(out[out.size() - 1]));
        if (title != L"NA") m->title = title;
        if (turl.rfind(L"http", 0) == 0 && turl.find(L'"') == std::wstring::npos) {
            RunProcess(SysExe(L"curl.exe") + L" -L --fail --silent --max-time 25 -o \"" + src + L"\" \"" + turl + L"\"", noop, nullptr);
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
    bool queued = false;
    for (const auto& o : g_q) queued = queued || o.url == url;
    if (queued) it.info = L"تنبيه: الرابط موجود في القائمة";
    else if (g_history.count(url)) it.info = L"تنبيه: نُزّل هذا الرابط من قبل";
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

// سحب الروابط (نصًا) من المتصفح وإفلاتها في النافذة
struct UrlDrop : IDropTarget {
    static FORMATETC Fmt() { return FORMATETC{CF_UNICODETEXT, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL}; }
    bool ok = false;
    void Effect(DWORD* e) { *e = !ok ? DROPEFFECT_NONE : (*e & DROPEFFECT_COPY) ? DROPEFFECT_COPY : (*e & DROPEFFECT_LINK); }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** out) override {
        if (id == IID_IUnknown || id == IID_IDropTarget) { *out = this; return S_OK; }
        *out = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return 1; }  // كائن ثابت
    ULONG STDMETHODCALLTYPE Release() override { return 1; }
    HRESULT STDMETHODCALLTYPE DragEnter(IDataObject* d, DWORD, POINTL, DWORD* e) override {
        FORMATETC f = Fmt();
        ok = d->QueryGetData(&f) == S_OK;
        Effect(e);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE DragOver(DWORD, POINTL, DWORD* e) override { Effect(e); return S_OK; }
    HRESULT STDMETHODCALLTYPE DragLeave() override { return S_OK; }
    HRESULT STDMETHODCALLTYPE Drop(IDataObject* d, DWORD, POINTL, DWORD* e) override {
        Effect(e);
        FORMATETC f = Fmt();
        STGMEDIUM m{};
        if (d->GetData(&f, &m) != S_OK) return S_OK;
        std::wstring all;
        if (const wchar_t* p = (const wchar_t*)GlobalLock(m.hGlobal)) { all = p; GlobalUnlock(m.hGlobal); }
        ReleaseStgMedium(&m);
        int n = 0;
        std::wstring line;
        for (wchar_t c : all + L"\n") {
            if (c != L'\n' && c != L'\r') { line += c; continue; }
            line = Trim(line);
            if (line.rfind(L"http", 0) == 0 && AddUrl(line)) n++;
            line.clear();
        }
        if (n) {
            RefreshList();
            SetStatus(L"أُضيف " + std::to_wstring(n) + L" رابط إلى القائمة.");
            if (g_active) Pump();
        }
        return S_OK;
    }
};
static UrlDrop g_drop;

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
        SetStatus(QueueSummary());
        if (g_beep) MessageBeep(MB_ICONASTERISK);
        if (!IsWindowVisible(hMain)) TrayBalloon(L"yt-dlp Pro", QueueSummary().c_str());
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
