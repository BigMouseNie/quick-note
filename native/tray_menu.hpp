#pragma once
RECT fit(RECT r);
void openSettings();
void quit();

// The tray must remain interactive even when the note is hidden or click-through.
struct TrayPopup {
    enum Row { Show, Settings, Pin, Pass, Mini, Exit, Count };
    HWND handle = nullptr;
    EdgeStrips edges;
    int over = -1, pressed = -1;
    static constexpr int minWidth = 144;
    int menuWidth = minWidth;
    static constexpr int menuHeight = 140;
    RECT row(int i) const {
        int y = 4 + 20 * i + (i >= Pin ? 6 : 0) + (i >= Exit ? 6 : 0);
        return box(4, y, menuWidth - 4, y + 20);
    }
    int hit(POINT pt) const {
        for (int i = 0; i < Count; i++) {
            RECT r = row(i);
            if (PtInRect(&r, pt))
                return i;
        }
        return -1;
    }
    bool checked(int i) const {
        return (i == Pin && db.pin) || (i == Pass && pass) || (i == Mini && db.mini);
    }
    void draw(HDC dc) const {
        drawFrame(dc, handle);
        int iconIds[] = {8, 3, 2, 1, 7, 9};
        const wchar_t *titles[] = {L"显示笔记", L"设置", L"置顶", L"鼠标穿透", L"极简模式", L"退出"};
        COLORREF blue = GetGValue(bg) > 130 ? RGB(30, 102, 209) : RGB(135, 193, 255);
        for (int i = 0; i < Count; i++) {
            auto r = row(i);
            bool active = checked(i);
            if (i == Pin || i == Exit)
                fill(dc, {px(9), r.top - px(3), px(menuWidth - 9), r.top - px(3) + 1}, rule);
            if (i == over)
                fill(dc, r, tint, 4);
            COLORREF c = i == Mini ? blue : active || i == over ? accent : muted;
            RECT symbol = {r.left + px(3), r.top, r.left + px(19), r.bottom};
            titleIcon(dc, iconIds[i], symbol, c, 0);
            label(dc, titles[i], {r.left + px(23), r.top, r.right - px(17), r.bottom},
                  i == over ? accent : ink, trayFont);
            int key = i == Show ? 0 : i == Pass ? 1 : -1;
            if (key >= 0 && hot[key])
                label(dc, db.keys[key].label(), {r.left + px(70), r.top, r.right - px(18), r.bottom}, muted,
                      trayKeyFont, DT_RIGHT);
            if (active)
                appearanceList.mark(dc, r.right - px(9), (r.top + r.bottom) / 2, c, true);
        }
    }
    void close() {
        if (!handle)
            return;
        HWND old = handle;
        handle = nullptr;
        pressed = over = -1;
        DestroyWindow(old);
        edges = {};
    }
    void open(POINT p) {
        if (settings) {
            SetForegroundWindow(settings);
            return;
        }
        if (handle) {
            close();
            return;
        }
        notePopup.close();
        menuWidth = minWidth;
        HDC dc = GetDC(win);
        auto prev = SelectObject(dc, trayKeyFont);
        for (int i = 0; i < 2; i++)
            if (hot[i]) {
                SIZE sz{};
                auto key = db.keys[i].label();
                GetTextExtentPoint32(dc, key.c_str(), int(key.size()), &sz);
                menuWidth = max(menuWidth, 99 + dip(sz.cx));
            }
        SelectObject(dc, prev);
        ReleaseDC(win, dc);
        int w = px(menuWidth), h = px(menuHeight);
        RECT r = fit({p.x - w, p.y - h - px(4), p.x, p.y - px(4)});
        if (r.bottom > p.y)
            r = fit({p.x - w, p.y + px(4), p.x, p.y + px(4) + h});
        handle = CreateWindowEx(WS_EX_TOOLWINDOW | WS_EX_TOPMOST, L"QNTrayMenu", L"QuickNote 菜单", WS_POPUP,
                                r.left, r.top, w, h, nullptr, nullptr, app, nullptr);
        if (!handle) {
            warn(L"无法打开托盘菜单");
            return;
        }
        shapeWindow(handle);
        ShowWindow(handle, SW_SHOW);
        SetForegroundWindow(handle);
        edges.update(handle);
        invalidate(handle);
    }
    void choose(int i) {
        close();
        switch (i) {
        case Show:
            showNote();
            break;
        case Settings:
            openSettings();
            break;
        case Pin:
            togglePin();
            break;
        case Pass:
            togglePass();
            break;
        case Mini:
            mini();
            break;
        case Exit:
            quit();
            break;
        }
    }
    bool key(int k) {
        switch (k) {
        case VK_ESCAPE:
            close();
            return true;
        case VK_UP:
            over = over <= 0 ? Count - 1 : over - 1;
            break;
        case VK_TAB:
        case VK_DOWN:
            over = (over + 1) % Count;
            break;
        case VK_HOME:
            over = 0;
            break;
        case VK_END:
            over = Count - 1;
            break;
        case VK_SPACE:
        case VK_RETURN:
            if (over >= 0)
                choose(over);
            return true;
        default:
            return false;
        }
        invalidate(handle);
        return true;
    }
    LRESULT message(UINT m, WPARAM w, LPARAM l, POINT p) {
        switch (m) {
        case WM_ACTIVATE:
            if (LOWORD(w) == WA_INACTIVE)
                PostMessage(handle, WM_CLOSE, 0, 0);
            break;
        case WM_CLOSE:
        case WM_CANCELMODE:
            close();
            return 0;
        case WM_MOUSEMOVE: {
            int i = hit(p);
            if (over != i) {
                over = i;
                invalidate(handle);
            }
            TRACKMOUSEEVENT tr{sizeof(tr), TME_LEAVE, handle, 0};
            TrackMouseEvent(&tr);
            return 0;
        }
        case WM_MOUSELEAVE:
            over = pressed = -1;
            invalidate(handle);
            return 0;
        case WM_LBUTTONDOWN:
            pressed = hit(p);
            return 0;
        case WM_LBUTTONUP: {
            int i = hit(p);
            if (i >= 0 && i == pressed)
                choose(i);
            else
                pressed = -1;
            return 0;
        }
        }
        return DefWindowProc(handle, m, w, l);
    }
};
TrayPopup trayPopup;
