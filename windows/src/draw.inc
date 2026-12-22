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
