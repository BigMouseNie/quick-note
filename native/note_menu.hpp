#pragma once
RECT fit(RECT r);
void runNoteAction(S name, int command);

// This owned popup stays above both editor layers, including on narrow windows.
// The owner retains keyboard focus and mouse capture until dismissal.
struct NotePopup {
    HWND handle = nullptr;
    EdgeStrips edges;
    int hoverRow = -1;
    static constexpr int menuWidth = 174, menuHeight = 151;
    Names recent;
    int recentWidth = 0;
    int count() const { return recent.empty() ? 4 : int(recent.size()); }
    RECT row(int i) const {
        if (!recent.empty())
            return box(7, 38 + 32 * i, recentWidth - 7, 69 + 32 * i);
        int y = 6 + 33 * i + (i == 3 ? 8 : 0);
        return box(6, y, menuWidth - 6, y + 32);
    }
    int hit(POINT local) const {
        for (int i = 0; i < count(); ++i) {
            RECT r = row(i);
            if (PtInRect(&r, local))
                return i;
        }
        return -1;
    }
    void symbol(HDC dc, int i, RECT r, COLORREF c) const {
        Gdiplus::Graphics g(dc);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
        float size = px(18);
        g.TranslateTransform(r.left + px(10), (r.top + r.bottom - size) / 2);
        g.ScaleTransform(size / 24, size / 24);
        Gdiplus::Pen pen(colorOf(c), 1.8f);
        pen.SetLineJoin(Gdiplus::LineJoinRound);
        pen.SetLineCap(Gdiplus::LineCapRound, Gdiplus::LineCapRound, Gdiplus::DashCapRound);
        Gdiplus::GraphicsPath path;
        switch (i) {
        case 0: {
            Gdiplus::Point nib[] = {{3, 17}, {16, 4}, {20, 8}, {7, 21}, {3, 21}};
            path.AddPolygon(nib, 5);
            path.StartFigure();
            path.AddLine(13, 7, 17, 11);
            break;
        }
        case 1:
            roundedPath(path, 8, 8, 13, 13, 2);
            path.StartFigure();
            path.AddLine(5, 16, 4, 16);
            path.AddArc(2, 12, 4, 4, 90.f, 90.f);
            path.AddArc(2, 2, 4, 4, 180.f, 90.f);
            path.AddArc(12, 2, 4, 4, 270.f, 90.f);
            path.AddLine(16, 4, 16, 5);
            break;
        case 2: {
            Gdiplus::Point folder[] = {{2, 7}, {2, 5}, {9, 5}, {12, 8}, {22, 8}, {22, 19}, {2, 19}};
            path.AddPolygon(folder, 7);
            break;
        }
        case 3:
            path.AddLine(3, 6, 21, 6);
            path.StartFigure();
            path.AddLine(9, 3, 15, 3);
            path.StartFigure();
            path.AddLine(5, 6, 6, 21);
            path.AddLine(6, 21, 18, 21);
            path.AddLine(18, 21, 19, 6);
            for (int x : {10, 14}) {
                path.StartFigure();
                path.AddLine(x, 10, x, 17);
            }
            break;
        }
        g.DrawPath(&pen, &path);
    }
    void draw(HDC dc) const {
        static const wchar_t *items[] = {L"重命名", L"创建副本", L"定位文件", L"移到回收站"};
        drawFrame(dc, handle);
        if (!recent.empty()) {
            label(dc, L"最近笔记", box(16, 5, recentWidth - 12, 36), ink, boldFont);
            label(dc, L"↑ ↓ 选择   Enter 打开", box(90, 5, recentWidth - 14, 36), muted, smallFont, DT_RIGHT);
            for (int i = 0; i < count(); i++) {
                auto r = row(i);
                bool active = i == hoverRow;
                auto c = active ? accent : ink;
                if (active)
                    fill(dc, r, tint, 5);
                label(dc, L"\uE7C3", box(10, 38 + 32 * i, 42, 69 + 32 * i), active ? accent : muted, icons,
                      DT_CENTER);
                r.left += px(36);
                r.right -= px(10);
                if (recent[i] == db.current) {
                    label(dc, L"当前", r, muted, smallFont, DT_RIGHT);
                    r.right -= px(40);
                }
                label(dc, recent[i], r, c);
            }
            return;
        }
        fill(dc, box(13, 108, menuWidth - 13, 109), rule);
        COLORREF danger = GetGValue(bg) > 130 ? RGB(186, 51, 57) : RGB(255, 140, 142);
        for (int i = 0; i < count(); ++i) {
            auto r = row(i);
            bool active = i == hoverRow;
            if (active)
                fill(dc, r, i == 3 ? panel : tint, 5);
            COLORREF c = i == 3 ? danger : active ? accent : ink;
            symbol(dc, i, r, i == 3 || active ? c : muted);
            r.left += px(38);
            label(dc, items[i], r, c);
        }
    }
    void close() {
        if (!handle)
            return;
        HWND old = handle;
        handle = nullptr;
        recent.clear();
        menuNote.clear();
        hoverRow = -1;
        if (GetCapture() == win)
            ReleaseCapture();
        DestroyWindow(old);
        edges = {};
        listPointer = {-1, -1};
        hover = -1;
        paint();
    }
    void openRecent() {
        close();
        if (pass || settings || editingName)
            return;
        auto entries = db.list();
        for (auto &name : entries) {
            if (find(db.recent.begin(), db.recent.end(), name) == db.recent.end())
                break;
            recent.push_back(name);
            if (recent.size() == 6)
                break;
        }
        if (recent.empty())
            recent.push_back(db.current);
        hoverRow = 0;
        recentWidth = clamp(width(win) - 20, 240, 340);
        int w = px(recentWidth), h = px(45 + 32 * count());
        RECT owner;
        GetWindowRect(win, &owner);
        LONG x = (owner.left + owner.right - w) / 2, y = (owner.top + owner.bottom - h) / 2;
        show(fit({x, y, x + w, y + h}), L"最近笔记");
    }
    void open(S name, POINT pt) {
        close();
        if (!drawer || pass || settings)
            return;
        SetForegroundWindow(win);
        setTip(win, -1);
        int w = px(menuWidth), h = px(menuHeight);
        RECT r = fit({pt.x, pt.y + px(3), pt.x + w, pt.y + px(3) + h});
        if (r.top <= pt.y)
            r = fit({pt.x, pt.y - h - px(3), pt.x + w, pt.y - px(3)});
        menuNote = move(name);
        show(r, L"笔记操作");
    }
    void show(RECT r, const wchar_t *title) {
        int w = r.right - r.left, h = r.bottom - r.top;
        handle = CreateWindowEx(WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, L"QNNoteMenu", title, WS_POPUP, r.left,
                                r.top, w, h, win, nullptr, app, nullptr);
        if (!handle) {
            recent.clear();
            menuNote.clear();
            warn(L"无法打开笔记菜单");
            return;
        }
        shapeWindow(handle);
        SetWindowPos(handle, HWND_TOP, r.left, r.top, w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
        edges.update(handle);
        SetCapture(win);
        invalidate(handle);
        paint();
    }
    void choose(int index) {
        if (!recent.empty()) {
            if (index < 0 || index >= count())
                return;
            S name = recent[index];
            close();
            if (name != db.current)
                load(name);
            return;
        }
        S target = menuNote;
        close();
        if (index < 0 || index >= 4 || target.empty())
            return;
        try {
            runNoteAction(target, index + 1);
        } catch (const exception &) {
            warn(L"无法操作这篇笔记，请检查文件是否存在和目录写入权限。");
        }
    }
    bool key(int k) {
        switch (k) {
        case VK_ESCAPE:
            close();
            break;
        case VK_DOWN:
            hoverRow = (hoverRow + 1) % count();
            break;
        case VK_UP:
            hoverRow = hoverRow <= 0 ? count() - 1 : hoverRow - 1;
            break;
        case VK_HOME:
            hoverRow = 0;
            break;
        case VK_END:
            hoverRow = count() - 1;
            break;
        case VK_RETURN:
        case VK_SPACE:
            if (hoverRow >= 0)
                choose(hoverRow);
            break;
        case VK_F2:
            if (recent.empty())
                choose(0);
            break;
        case VK_MENU:
            close();
            return false;
        }
        invalidate(handle);
        return true;
    }
    bool route(UINT msg, WPARAM w, POINT pt) {
        if (msg == WM_CAPTURECHANGED || msg == WM_CANCELMODE || msg == WM_HOTKEY ||
            (msg == WM_ACTIVATE && LOWORD(w) == WA_INACTIVE) || msg == WM_MOVE || msg == WM_SIZE) {
            close();
            return false;
        }
        if (msg == WM_LBUTTONUP || msg == WM_RBUTTONUP || msg == WM_MOUSEWHEEL)
            return true;
        if (msg != WM_MOUSEMOVE && msg != WM_LBUTTONDOWN && msg != WM_RBUTTONDOWN)
            return false;
        MapWindowPoints(win, handle, &pt, 1);
        int index = hit(pt);
        if (msg == WM_MOUSEMOVE) {
            if (hoverRow != index && (recent.empty() || index >= 0)) {
                hoverRow = index;
                invalidate(handle);
            }
            SetCursor(LoadCursor(nullptr, index < 0 ? IDC_ARROW : IDC_HAND));
        } else if (index >= 0 && (recent.empty() || msg == WM_LBUTTONDOWN))
            choose(index);
        else {
            RECT r;
            GetClientRect(handle, &r);
            if (!PtInRect(&r, pt)) {
                close();
                return msg != WM_RBUTTONDOWN;
            }
        }
        return true;
    }
};
NotePopup notePopup;
