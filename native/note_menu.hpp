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
    RECT row(int i) const {
        int y = 6 + 33 * i + (i == 3 ? 8 : 0);
        return box(6, y, menuWidth - 6, y + 32);
    }
    int hit(POINT local) const {
        for (int i = 0; i < 4; ++i) {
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
        fill(dc, box(13, 108, menuWidth - 13, 109), rule);
        COLORREF danger = GetGValue(bg) > 130 ? RGB(186, 51, 57) : RGB(255, 140, 142);
        for (int i = 0; i < 4; ++i) {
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
        handle = CreateWindowEx(WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, L"QNNoteMenu", L"笔记操作", WS_POPUP,
                                r.left, r.top, w, h, win, nullptr, app, nullptr);
        if (!handle) {
            warn(L"无法打开笔记操作菜单");
            return;
        }
        menuNote = move(name);
        shapeWindow(handle);
        SetWindowPos(handle, HWND_TOP, r.left, r.top, w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
        edges.update(handle);
        SetCapture(win);
        invalidate(handle);
        paint();
    }
    void choose(int index) {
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
            hoverRow = (hoverRow + 1) % 4;
            break;
        case VK_UP:
            hoverRow = hoverRow <= 0 ? 3 : hoverRow - 1;
            break;
        case VK_HOME:
            hoverRow = 0;
            break;
        case VK_END:
            hoverRow = 3;
            break;
        case VK_RETURN:
        case VK_SPACE:
            if (hoverRow >= 0)
                choose(hoverRow);
            break;
        case VK_F2:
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
            if (hoverRow != index) {
                hoverRow = index;
                invalidate(handle);
            }
            SetCursor(LoadCursor(nullptr, index < 0 ? IDC_ARROW : IDC_HAND));
        } else if (index >= 0)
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
