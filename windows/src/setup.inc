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
        SetReg(k, L"DisplayVersion", APP_VERSION);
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

    std::wstring cmd = SysExe(L"cmd.exe") + L" /c %SystemRoot%\\System32\\ping.exe 127.0.0.1 -n 3 >nul & rmdir /s /q \"" + g_appDir + L"\"";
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
