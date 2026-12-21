#pragma once
// The editable window needs a normal HWND for RichEdit, so its region contains
// only fully covered pixels. Two thin, input-transparent strips supply the
// fractional edge pixels without a second full-window bitmap.
constexpr int cornerRadius = 10;
struct CornerMask {
    int radius = px(cornerRadius);
    vector<BYTE> coverage, interior;
    vector<int> inset;
    CornerMask() : coverage(radius * radius), interior(radius * radius), inset(radius, 0) {
        constexpr int samples = 16;
        int diameter = 2 * radius * samples;
        for (int y = 0; y < radius; y++)
            for (int x = 0; x < radius; x++) {
                int inside = 0, inner = 0;
                const int innerDiameter = diameter - 2 * samples;
                for (int j = 0; j < samples; j++)
                    for (int i = 0; i < samples; i++) {
                        int dx = diameter - 2 * (x * samples + i) - 1,
                            dy = diameter - 2 * (y * samples + j) - 1;
                        int distance = dx * dx + dy * dy;
                        inside += distance <= diameter * diameter;
                        inner += distance <= innerDiameter * innerDiameter;
                    }
                int a = (inside * 255 + samples * samples / 2) / (samples * samples);
                coverage[y * radius + x] = BYTE(a);
                interior[y * radius + x] = BYTE((inner * 255 + samples * samples / 2) / (samples * samples));
                if (a != 255)
                    inset[y] = x + 1;
            }
    }
    // Both contours share a center. The border is exactly one device
    // pixel wide even when the logical radius rounds at fractional DPI.
    template <class Fn> void forEachInnerPixel(int w, int h, Fn visit) const {
        if (w < 2 * radius || h < 2 * radius)
            return;
        for (int y = 1; y < radius; ++y) {
            for (int x = max(1, inset[y]); x < radius; ++x) {
                int k = interior[y * radius + x];
                if (k == 255)
                    break;
                auto mix = [k](int border, int paper) {
                    return (border * (255 - k) + paper * k + 127) / 255;
                };
                auto c = RGB(mix(GetRValue(rule), GetRValue(bg)), mix(GetGValue(rule), GetGValue(bg)),
                             mix(GetBValue(rule), GetBValue(bg)));
                for (int col : {x, w - 1 - x})
                    for (int row : {y, h - 1 - y})
                        visit(col, row, c, 255 - k);
            }
        }
    }
    HRGN region(int w, int h) const {
        HRGN result = CreateRectRgn(0, 0, w, h);
        HRGN cut = CreateRectRgn(0, 0, 0, 0);
        for (int y = 0; y < radius; y++) {
            int n = inset[y];
            if (!n)
                continue;
            for (int row : {y, h - 1 - y})
                for (int col : {0, w - n}) {
                    SetRectRgn(cut, col, row, col + n, row + 1);
                    CombineRgn(result, result, cut, RGN_DIFF);
                }
        }
        DeleteObject(cut);
        return result;
    }
    DWORD edge(int x, int y) const {
        int a = coverage[y * radius + x];
        if (a == 255)
            return 0;
        return DWORD(a) << 24 | RGB((GetBValue(rule) * a + 127) / 255, (GetGValue(rule) * a + 127) / 255,
                                    (GetRValue(rule) * a + 127) / 255);
    }
};
const CornerMask &cornerMask() {
    static const CornerMask mask;
    return mask;
}
struct EdgeStrips {
    HWND strips[2]{};
    int lastWidth = 0;
    COLORREF lastColor = CLR_INVALID;
    void hide() {
        for (auto h : strips)
            if (h && IsWindowVisible(h))
                ShowWindow(h, SW_HIDE);
    }
    void update(HWND owner) {
        if (!IsWindowVisible(owner) || IsZoomed(owner) || IsIconic(owner)) {
            hide();
            return;
        }
        RECT r;
        GetWindowRect(owner, &r);
        const auto &mask = cornerMask();
        int w = r.right - r.left, n = mask.radius;
        if (w < 2 * n || r.bottom - r.top < 2 * n)
            return;
        bool redraw = w != lastWidth || lastColor != rule;
        for (int i = 0; i < 2; i++) {
            auto &h = strips[i];
            if (!h) {
                h = CreateWindowEx(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT,
                                   L"STATIC", L"", WS_POPUP, r.left, r.top, w, n, owner, nullptr, app,
                                   nullptr);
                if (!h)
                    return;
                redraw = true;
            }
            POINT pos{r.left, i ? r.bottom - n : r.top};
            if (redraw) {
                BITMAPINFO info{};
                info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
                info.bmiHeader.biWidth = w;
                info.bmiHeader.biHeight = -n;
                info.bmiHeader.biPlanes = 1;
                info.bmiHeader.biBitCount = 32;
                void *bits = nullptr;
                auto bitmap = CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
                if (!bitmap)
                    return;
                DWORD *pixels = static_cast<DWORD *>(bits);
                fill_n(pixels, w * n, 0);
                for (int y = 0; y < n; y++)
                    for (int x = 0; x < mask.inset[y]; x++) {
                        auto row = pixels + (i ? n - 1 - y : y) * w;
                        row[x] = row[w - 1 - x] = mask.edge(x, y);
                    }
                HDC dc = CreateCompatibleDC(nullptr);
                auto old = SelectObject(dc, bitmap);
                POINT from{};
                SIZE size{w, n};
                BLENDFUNCTION mode{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
                BOOL ok = UpdateLayeredWindow(h, nullptr, &pos, &size, dc, &from, 0, &mode, ULW_ALPHA);
                SelectObject(dc, old);
                DeleteDC(dc);
                DeleteObject(bitmap);
                if (!ok)
                    return;
            }
            SetWindowPos(h, nullptr, pos.x, pos.y, 0, 0,
                         SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOZORDER | SWP_SHOWWINDOW);
        }
        lastColor = rule;
        lastWidth = w;
    }
};
EdgeStrips mainEdges, settingsEdges;
