#pragma once
// Pixels in a 32-bit top-down DIB are BGRA, unlike COLORREF.
DWORD rgbPixel(COLORREF c) {
    return RGB(GetBValue(c), GetGValue(c), GetRValue(c));
}
struct InkBlend {
    DWORD selection = rgbPixel(GetSysColor(COLOR_HIGHLIGHT)),
          selectedText = rgbPixel(GetSysColor(COLOR_HIGHLIGHTTEXT));
    DWORD base = rgbPixel(bg), text;
    explicit InkBlend(COLORREF color = ink) : text(rgbPixel(color)) {}
    int opacity = (alpha() * 255 + 50) / 100;
    static int luminance(DWORD c) { return ((c >> 16) & 255) * 77 + ((c >> 8) & 255) * 102 + (c & 255) * 77; }
    int paperLight = luminance(base), contrast = luminance(text) - paperLight;

    // Recover grayscale glyph coverage. The lower window already contains a
    // translucent copy of the glyph, so subtract its contribution at edges.
    DWORD glyph(DWORD c) const {
        if (!contrast)
            return c | 0xff000000;
        int k = clamp((luminance(c) - paperLight) * 255 / contrast, 0, 255);
        return coverage(k, c);
    }
    DWORD coverage(int k, DWORD c) const {
        DWORD result = DWORD(k) << 24;
        for (int shift : {0, 8, 16}) {
            int b = (base >> shift) & 255, f = (text >> shift) & 255, v = (c >> shift) & 255;
            int channel = (k * f * 255 + (255 - k) * opacity * (b - v) + 32512) / 65025;
            result |= DWORD(clamp(channel, 0, k)) << shift;
        }
        return result;
    }
    DWORD pixel(DWORD raw, bool body) const {
        DWORD c = raw & 0xffffff;
        if (c == base)
            return 0;
        if (c == text)
            return c | 0xff000000;
        if (body && contrast && c != selection && c != selectedText)
            return glyph(c);
        // Keep saturated icon colours and soften antialiased edges in the chrome.
        if (c == rgbPixel(rule) || c == rgbPixel(tint) || c == rgbPixel(accent) || c == rgbPixel(muted))
            return c | 0xff000000;
        int distance = 0;
        for (int shift : {0, 8, 16})
            distance = max(distance, abs(int((c >> shift) & 255) - int((base >> shift) & 255)));
        int k = min(255, distance * 255 / 128);
        DWORD result = DWORD(k) << 24;
        for (int shift : {0, 8, 16}) {
            int b = (base >> shift) & 255, v = (c >> shift) & 255;
            int channel = v - (255 - k) * (b * 255 + opacity * (v - b)) / 65025;
            result |= DWORD(clamp(channel, 0, k)) << shift;
        }
        return result;
    }
};
void printChildren(HDC dc) {
    for (HWND child : {edit, field, findInput, replaceInput}) {
        if (!IsWindowVisible(child))
            continue;
        RECT r;
        GetClientRect(child, &r);
        MapWindowPoints(child, win, (POINT *)&r, 2);
        int saved = SaveDC(dc);
        IntersectClipRect(dc, child == edit ? max(int(r.left), px(slide)) : r.left, r.top, r.right, r.bottom);
        if (child == edit && finder.visible) {
            RECT panel = finder.bounds();
            ExcludeClipRect(dc, panel.left, panel.top, panel.right, panel.bottom);
        }
        SetViewportOrgEx(dc, r.left, r.top, nullptr);
        SendMessage(child, WM_PRINTCLIENT, (WPARAM)dc, PRF_CLIENT | PRF_ERASEBKGND);
        RestoreDC(dc, saved);
    }
}
bool presentInk(HDC dc, DWORD *pixels, int w, int h) {
    DWORD *originPixels = pixels;
    printChildren(dc);
    RECT input{};
    bool hint = IsWindowVisible(field) && !GetWindowTextLength(field);
    if (IsWindowVisible(field)) {
        GetClientRect(field, &input);
        MapWindowPoints(field, win, (POINT *)&input, 2);
    }
    // Draw hints on plain paper and convert their coverage to premultiplied
    // alpha without compensating for a second copy on the lower window.
    InkBlend cue(alpha() < 70 ? ink : muted), passInk(passColor());
    cue.opacity = passInk.opacity = 0;
    if (hint) {
        RECT r = input;
        InflateRect(&r, -px(6), 0);
        label(dc, fieldHint(), r, alpha() < 70 ? ink : muted, ui);
    }
    if (!IsRectEmpty(&passBounds))
        label(dc, passMessage, passBounds, passColor(), passFont, DT_RIGHT);
    GdiFlush();
    RECT editor;
    GetClientRect(edit, &editor);
    MapWindowPoints(edit, win, (POINT *)&editor, 2);
    editor.left = max(editor.left, LONG(px(slide)));
    InkBlend blend, secondary(muted), highlight(accent);
    int numberStart = px(leftEdge()), numberEnd = px(editLeft() - 6);
    int footerTop = finder.compact() ? h : h - px(28);

    // RichEdit uses a blended selection colour when focus is in the find bar.
    // Preserve its RGB instead of interpreting the highlight as glyph coverage.
    POINT matchStart{}, matchEnd{};
    int matchHeight = 0;
    if (finder.visible && finder.current >= 0) {
        int cp = finder.matches[finder.current];
        matchStart = charPoint(cp);
        matchEnd = charPoint(cp + finder.length);
        int line = SendMessage(edit, EM_EXLINEFROMCHAR, 0, cp);
        int next = SendMessage(edit, EM_LINEINDEX, line + 1, 0);
        if (next >= 0)
            matchHeight = charPoint(next).y - matchStart.y;
        if (matchHeight <= 0 || matchHeight > px(db.size * 2)) {
            auto old = SelectObject(dc, body);
            TEXTMETRIC tm{};
            GetTextMetrics(dc, &tm);
            SelectObject(dc, old);
            matchHeight = tm.tmHeight;
        }
        MapWindowPoints(edit, win, &matchStart, 1);
        MapWindowPoints(edit, win, &matchEnd, 1);
    }
    RECT findArea = finder.bounds();
    int radius = px(7);
    int xEnd = px(slide), yStart = px(top()), yEnd = px(bottom());
    for (int y = 0; y < h; y++) {
        bool row = y >= editor.top && y < editor.bottom;
        bool match = row && matchHeight && y >= matchStart.y && y < matchEnd.y + matchHeight;
        int matchLeft = y < matchStart.y + matchHeight ? max(editor.left, matchStart.x) : editor.left;
        int matchRight = y >= matchEnd.y ? min(editor.right, matchEnd.x) : editor.right;
        for (int x = 0; x < w; x++, pixels++) {
            DWORD c = *pixels & 0xffffff;
            if (x >= findArea.left && x < findArea.right && y >= findArea.top && y < findArea.bottom) {
                int dx = radius - min(x - findArea.left, findArea.right - 1 - x);
                int dy = radius - min(y - findArea.top, findArea.bottom - 1 - y);
                int coverage = 255;
                if (dx > 0 && dy > 0) {
                    double d = hypot(dx - 0.5, dy - 0.5);
                    coverage = clamp(int((radius + 0.5 - d) * 255), 0, 255);
                }
                *pixels = (DWORD(coverage) << 24) |
                          RGB(GetRValue(c) * coverage / 255, GetGValue(c) * coverage / 255,
                              GetBValue(c) * coverage / 255);
            } else if (match && x >= matchLeft && x < matchRight && (y - matchStart.y + 1) % matchHeight == 0)
                *pixels = rgbPixel(accent) | 0xff000000;
            else if (c == blend.base)
                *pixels = 0;
            else if (match && x >= matchLeft && x < matchRight)
                *pixels = c | 0xff000000;
            else if (x >= input.left && x < input.right && y >= input.top && y < input.bottom)
                *pixels = hint ? cue.glyph(c) : blend.pixel(c, true);
            else if (x >= passBounds.left && x < passBounds.right && y >= passBounds.top &&
                     y < passBounds.bottom)
                *pixels = passInk.glyph(c);
            else if (x < xEnd && y >= yStart && y < yEnd)
                *pixels = c | 0xff000000;
            else if (x >= titleText.left && x < titleText.right && y >= titleText.top && y < titleText.bottom)
                *pixels = blend.glyph(c);
            else if (!db.mini && y >= footerTop && y < h - 2 && x > 0 && x < w - 1 && c != rgbPixel(rule))
                *pixels = (dirty && x < footerStatus.right ? highlight : secondary).glyph(c);
            else if (db.numbers && row && x >= numberStart && x < numberEnd && c != rgbPixel(rule))
                *pixels = secondary.glyph(c);
            else
                *pixels = blend.pixel(c, row && x >= editor.left && x < editor.right);
        }
    }
    // A partially covered frame pixel needs the same alpha correction as
    // a glyph edge, even when the border and paper have very similar tones.
    if (!IsZoomed(win)) {
        InkBlend frame(rule);
        cornerMask().forEachInnerPixel(w, h, [&](int x, int y, COLORREF c, int k) {
            originPixels[y * w + x] = frame.coverage(k, rgbPixel(c));
        });
    }
    if (column.active()) {
        Gdiplus::Bitmap image(w, h, w * 4, PixelFormat32bppPARGB, reinterpret_cast<BYTE *>(originPixels));
        Gdiplus::Graphics g(&image);
        g.SetClip(
            Gdiplus::Rect(editor.left, editor.top, editor.right - editor.left, editor.bottom - editor.top));
        POINT offset{};
        MapWindowPoints(edit, win, &offset, 1);
        if (finder.visible)
            g.ExcludeClip(Gdiplus::Rect(findArea.left, findArea.top, findArea.right - findArea.left,
                                        findArea.bottom - findArea.top));
        column.draw(g, offset);
    }
    if (!floatingButtons.empty()) {
        Gdiplus::Bitmap headerBitmap(w, min(h, px(38)), w * 4, PixelFormat32bppPARGB,
                                     reinterpret_cast<BYTE *>(originPixels));
        Gdiplus::Graphics g(&headerBitmap);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
        for (const auto &item : floatingButtons) {
            auto r = item.rect;
            if (item.background != CLR_INVALID) {
                g.ResetTransform();
                Gdiplus::SolidBrush brush(colorOf(item.background));
                Gdiplus::GraphicsPath path;
                roundedPath(path, r.left, r.top, r.right - r.left, r.bottom - r.top, px(5));
                g.FillPath(&brush, &path);
            }
            drawIcon(g, item.id, r, item.foreground, item.glyph);
        }
    }
    POINT origin{};
    ClientToScreen(win, &origin);
    POINT source{};
    SIZE size{w, h};
    BLENDFUNCTION mode{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    return UpdateLayeredWindow(overlay, nullptr, &origin, &size, dc, &source, 0, &mode, ULW_ALPHA);
}
