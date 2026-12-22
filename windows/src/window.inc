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
static void RevealFile(const std::wstring& f) {
    if (f.empty() || !FileExists(f)) { SetStatus(L"الملف غير موجود (ربما نُقل أو حُذف)."); return; }
    std::wstring args = L"/select,\"" + f + L"\"";
    ShellExecuteW(nullptr, L"open", L"explorer.exe", args.c_str(), nullptr, SW_SHOWNORMAL);
}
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
        if (m == WM_LBUTTONDBLCLK) {
            DWORD r = (DWORD)SendMessageW(h, LB_ITEMFROMPOINT, 0, l);
            int i = LOWORD(r);
            if (!HIWORD(r) && i < (int)g_q.size() && g_q[i].st == ST_DONE) RevealFile(g_q[i].file);
        }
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

static void CheckAppUpdate();
static void OnDpiChanged(HWND hwnd, int dpi, const RECT& r);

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
        LoadQueue();
        {   // رابط الحافظة الموجود سلفًا لا نتركه في الخانة، حتى لا يضيفه زر «بدء» مرة ثانية
            std::wstring u = Trim(GetText(hUrl));
            bool known = g_history.count(u) > 0;
            for (const auto& it : g_q) known = known || it.url == u;
            if (known) SetWindowTextW(hUrl, L"");
        }
        RegisterDragDrop(hwnd, &g_drop);
        RefreshList();
        SetTimer(hwnd, 1, 1000, nullptr);
        StartMaintain(g_auto);
        if (g_auto) std::thread(CheckAppUpdate).detach();
        return 0;
    }
    case WM_SIZE:
        if (wp != SIZE_MINIMIZED) Relayout();
        else if (g_bg && !g_quitting) HideToTray();
        return 0;
    case 0x02E0:  // WM_DPICHANGED
        OnDpiChanged(hwnd, HIWORD(wp), *(RECT*)lp);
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
    case WM_APP_FILE: {
        auto* f = (std::wstring*)lp;
        if (Item* it = FindItem((int)wp)) it->file = *f;
        delete f;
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
        if (!m->jpg.empty() && !FindItem(m->id)) DeleteFileW(m->jpg.c_str());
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
                it.info = L"اكتمل التحميل — انقر مرتين لفتح مكانه";
                AddHistory(it.url);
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
            SetStatus(anyPaused ? std::wstring(L"تم الإيقاف المؤقت. اضغط «بدء / استئناف» للمتابعة.") : QueueSummary());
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
    case WM_ENDSESSION:
        if (wp) SaveQueue();
        return 0;
    case WM_DESTROY:
        SaveQueue();
        RevokeDragDrop(hwnd);
        TrayRemove();
        KillTimer(hwnd, 1);
        SaveSettings();
        for (auto& it : g_q) KillJob(it.job);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// إشعار فقط: لا ننزّل ولا نستبدل البرنامج تلقائيًا
static void CheckAppUpdate() {
    std::string json;
    RunProcess(SysExe(L"curl.exe") + L" -L --fail --silent --max-time 15 https://api.github.com/repos/kilonsat/yt-dlp-Pro/releases/latest",
               [&](const std::string& l) { json += l; }, nullptr);
    std::string tag = ReleaseTag(json);
    // إصدارات Android تُنشر في الصفحة نفسها، فلا ننبه إلا إن وُجد ملف Windows
    if (tag.empty() || json.find("YtDlpPro-windows") == std::string::npos) return;
    if (NewerVersion(tag, WToUtf8(APP_VERSION)))
        LogW(L"يتوفر إصدار جديد من البرنامج (" + Utf8ToW(tag) + L"): https://github.com/kilonsat/yt-dlp-Pro/releases/latest");
}

static void MakeFonts() {
    auto F = [](int px, int weight, const wchar_t* face) {
        return CreateFontW(-S(px), 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, face);
    };
    g_fUI = F(15, FW_NORMAL, L"Segoe UI");
    g_fSmall = F(13, FW_NORMAL, L"Segoe UI");
    g_fTitle = F(26, FW_BOLD, L"Segoe UI");
    g_fMono = F(13, FW_NORMAL, L"Consolas");
}

// نصغّر المقياس إن لم تتسع الشاشة لارتفاع النافذة
static void SetScale(int dpi, const RECT& work) {
    g_dpi = dpi;
    while (g_dpi > 72 && S(800) + S(60) > (work.bottom - work.top)) g_dpi -= 4;
}

static void OnDpiChanged(HWND hwnd, int dpi, const RECT& r) {
    MONITORINFO mi{sizeof(mi)};
    GetMonitorInfoW(MonitorFromRect(&r, MONITOR_DEFAULTTONEAREST), &mi);
    SetScale(dpi, mi.rcWork);
    HFONT old[] = {g_fUI, g_fSmall, g_fTitle, g_fMono};
    MakeFonts();
    HFONT now[] = {g_fUI, g_fSmall, g_fTitle, g_fMono};
    for (HWND c = GetWindow(hwnd, GW_CHILD); c; c = GetWindow(c, GW_HWNDNEXT)) {
        HFONT f = (HFONT)SendMessageW(c, WM_GETFONT, 0, 0);
        for (int i = 0; i < 4; i++)
            if (f == old[i]) { SendMessageW(c, WM_SETFONT, (WPARAM)now[i], TRUE); break; }
    }
    for (HFONT f : old) DeleteObject(f);
    SendMessageW(hList, LB_SETITEMHEIGHT, 0, S(72));
    for (auto& it : g_q) {  // الصور المصغّرة مرسومة بالمقاس القديم
        if (!it.pic) continue;
        if (HBITMAP bmp = LoadThumb(g_appDir + L"\\thumbs\\" + std::to_wstring(it.id) + L".jpg"))
            it.pic = std::shared_ptr<void>(bmp, [](void* p) { DeleteObject((HBITMAP)p); });
    }
    SetWindowPos(hwnd, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOZORDER | SWP_NOACTIVATE);
    Relayout();
    RedrawWindow(hwnd, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int nShow) {
    // دقة لكل شاشة (Windows 10 1703 فأحدث)، وإلا دقة النظام
    using SetCtxFn = BOOL(WINAPI*)(HANDLE);
    auto setCtx = (SetCtxFn)(void*)GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetProcessDpiAwarenessContext");
    if (!setCtx || !setCtx((HANDLE)-4)) SetProcessDPIAware();
    HDC sdc = GetDC(nullptr);
    int dpi = GetDeviceCaps(sdc, LOGPIXELSX);
    ReleaseDC(nullptr, sdc);
    RECT wa{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    SetScale(dpi, wa);

    OleInitialize(nullptr);
    InitPaths();

    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    bool uninstall = false;
    for (int i = 1; argv && i < argc; i++) if (_wcsicmp(argv[i], L"/uninstall") == 0) uninstall = true;
    if (argv) LocalFree(argv);

    LoadSettings();
    ApplyTheme();
    MakeFonts();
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
