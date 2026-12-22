#pragma once
// A real mouse cursor stays opaque above the layered editor. Both edges
// contrast with the desktop even when the note background is invisible.
struct TextPointer {
    HCURSOR handle{};
    HCURSOR get() {
        if (handle)
            return handle;
        int w = GetSystemMetrics(SM_CXCURSOR), h = GetSystemMetrics(SM_CYCURSOR);
        BITMAPINFO info{};
        auto &header = info.bmiHeader;
        header.biSize = sizeof(header);
        header.biWidth = w;
        header.biHeight = -h;
        header.biPlanes = 1;
        header.biBitCount = 32;
        void *pixels = nullptr;
        HBITMAP color = CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, &pixels, nullptr, 0);
        HBITMAP mask = CreateBitmap(w, h, 1, 1, nullptr);
        if (color && mask) {
            auto data = static_cast<DWORD *>(pixels);
            int cx = w / 2, cy = h / 2, stem = max(2, MulDiv(w, 2, 32)), edge = max(1, MulDiv(w, 1, 32));
            int half = max(4, h * 10 / 32), arm = max(3, w * 4 / 32);
            for (int y = 0; y < h; y++)
                for (int x = 0; x < w; x++) {
                    int dx = abs(2 * (x - cx) + (stem % 2 == 0)), dy = abs(y - cy);
                    auto inside = [&](int pad) {
                        return dy <= half + pad &&
                               (dx < stem + 2 * pad || (dx <= 2 * (arm + pad) && dy > half - stem - pad));
                    };
                    data[y * w + x] = inside(0) ? 0xff101010u : inside(edge) ? 0xffffffffu : 0;
                }
            ICONINFO cursor{FALSE, DWORD(cx), DWORD(cy), mask, color};
            handle = CreateIconIndirect(&cursor);
        }
        DeleteObject(mask);
        DeleteObject(color);
        return handle ? handle : LoadCursor(nullptr, IDC_IBEAM);
    }
    ~TextPointer() {
        if (handle)
            DestroyCursor(handle);
    }
} textPointer;

// Keep the control's caret for position, IME and accessibility. Draw just the
// visible bar separately so window opacity never washes it out.
constexpr UINT caretMsg = WM_APP + 11;
struct EditorCaret {
    HWND bar{}, owner{};
    RECT last{};
    COLORREF color = CLR_INVALID;
    bool pending = false, lit = false, composing = false;
    UINT interval = 0;

    static LRESULT CALLBACK draw(HWND h, UINT msg, WPARAM w, LPARAM l, UINT_PTR, DWORD_PTR) {
        if (msg == WM_PAINT) {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(h, &ps);
            SetDCBrushColor(dc, accent);
            FillRect(dc, &ps.rcPaint, (HBRUSH)GetStockObject(DC_BRUSH));
            EndPaint(h, &ps);
            return 0;
        }
        return DefSubclassProc(h, msg, w, l);
    }
    bool create() {
        if (bar)
            return true;
        bar = CreateWindowEx(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT | WS_EX_LAYERED,
                             L"STATIC", L"", WS_POPUP, 0, 0, 1, 1, win, nullptr, app, nullptr);
        if (bar && SetWindowSubclass(bar, draw, 1, 0) && SetLayeredWindowAttributes(bar, 0, 255, LWA_ALPHA))
            return true;
        if (bar)
            DestroyWindow(bar);
        bar = nullptr;
        return false;
    }
    void stop() {
        if (!owner)
            return;
        KillTimer(win, CaretBlink);
        ShowWindow(bar, SW_HIDE);
        ShowCaret(owner);
        owner = nullptr;
    }
    bool position(HWND h, RECT &r, bool &visible) {
        if ((h != edit && h != field && h != findInput && h != replaceInput) || composing || pass ||
            !IsWindowEnabled(win) || IsIconic(win) || !IsWindowVisible(h) ||
            (h == edit && (drawer || columnActive)))
            return false;
        GUITHREADINFO info{};
        info.cbSize = sizeof(info);
        if (!GetGUIThreadInfo(GetCurrentThreadId(), &info) || info.hwndCaret != h)
            return false;
        visible = info.flags & GUI_CARETBLINKING;
        DWORD start{}, end{};
        SendMessage(h, EM_GETSEL, (WPARAM)&start, (LPARAM)&end);
        if (start != end)
            return false;
        r = info.rcCaret;
        int width = max(px(2), int(r.right - r.left));
        RECT bounds;
        GetClientRect(h, &bounds);
        if (r.left < 0 || r.left > bounds.right)
            return false;
        r.left = max(0L, min(r.left, bounds.right - width));
        r.right = r.left + width;
        if (!IntersectRect(&r, &r, &bounds))
            return false;
        MapWindowPoints(h, win, (POINT *)&r, 2);
        GetClientRect(win, &bounds);
        if (h == edit)
            bounds.left = px(slide);
        if (!IntersectRect(&r, &r, &bounds))
            return false;
        if (h == edit) {
            RECT panel = findBounds(), overlap{};
            if (IntersectRect(&overlap, &r, &panel))
                return false;
        }
        MapWindowPoints(win, nullptr, (POINT *)&r, 2);
        return true;
    }
    void update(bool blink = false) {
        HWND h = GetFocus();
        if (owner != h)
            stop();
        RECT r;
        bool visible;
        if (!ready || !position(h, r, visible) || !create()) {
            stop();
            return;
        }
        // RichEdit can recreate the native caret during a keystroke.
        if (visible && !HideCaret(h)) {
            stop();
            return;
        }
        if (!visible && !owner)
            return;
        UINT ms = GetCaretBlinkTime();
        bool changed = !owner || !EqualRect(&r, &last) || color != accent || interval != ms;
        if (!changed && !blink)
            return;
        owner = h;
        if (changed) {
            interval = ms;
            KillTimer(win, CaretBlink);
            if (ms && ms != INFINITE)
                SetTimer(win, CaretBlink, ms, nullptr);
            lit = true;
        } else
            lit = !lit;
        last = r;
        color = accent;
        if (!lit) {
            ShowWindow(bar, SW_HIDE);
            return;
        }
        SetWindowPos(bar, HWND_TOP, r.left, r.top, r.right - r.left, r.bottom - r.top,
                     SWP_NOACTIVATE | SWP_SHOWWINDOW);
        RedrawWindow(bar, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
    }
    void request() {
        if (ready && !pending)
            pending = PostMessage(win, caretMsg, 0, 0);
    }
} editorCaret;

LRESULT CALLBACK caretProc(HWND h, UINT msg, WPARAM w, LPARAM l, UINT_PTR, DWORD_PTR) {
    if (msg == WM_KILLFOCUS || msg == WM_IME_STARTCOMPOSITION) {
        editorCaret.composing = msg == WM_IME_STARTCOMPOSITION;
        editorCaret.stop();
    }
    if (msg == WM_IME_ENDCOMPOSITION)
        editorCaret.composing = false;
    auto result = DefSubclassProc(h, msg, w, l);
    switch (msg) {
    case WM_SETFOCUS:
    case WM_CHAR:
    case WM_KEYDOWN:
    case WM_KEYUP:
    case WM_IME_ENDCOMPOSITION:
    case WM_LBUTTONDOWN:
    case WM_LBUTTONUP:
    case WM_LBUTTONDBLCLK:
    case WM_MOUSEWHEEL:
    case WM_MOUSEHWHEEL:
    case WM_HSCROLL:
    case WM_VSCROLL:
    case EM_SETSEL:
    case WM_PAINT:
        editorCaret.request();
        break;
    }
    return result;
}
