#pragma once
int alpha() {
    return pass && db.overrideAlpha ? db.passOpacity : db.opacity;
}
int gutter() {
    return db.numbers ? max(40, 16 + int(to_wstring(starts.size()).size()) * digitWidth) : 8;
}
int leftEdge() {
    return width(win) >= 545 && !db.mini ? slide : 0;
}
int editLeft() {
    return leftEdge() + gutter() + 6;
}
int editTop() {
    return top() + finder.space() + (db.mini || finder.space() ? 3 : 10);
}
int fieldPos() {
    if (editingName && !renameTarget.empty() && height(win) >= 220)
        return listY() + 36 * (selected - first) + 4;
    return top() + (height(win) < 220 ? 6 : 44);
}
#include "scroll.hpp"
void shapeWindow(HWND h) {
    RECT r;
    GetClientRect(h, &r);
    if (IsRectEmpty(&r) || IsIconic(h))
        return;
    bool square = IsZoomed(h);
    // SetWindowRgn can synchronously issue another size notification.
    static bool updating = false;
    if (updating)
        return;
    updating = true;
    auto apply = [&](HWND target) {
        HRGN region = square ? nullptr : cornerMask().region(r.right, r.bottom);
        if (!SetWindowRgn(target, region, TRUE) && region)
            DeleteObject(region);
    };
    apply(h);
    if (h == win && overlay)
        apply(overlay);
    updating = false;
}
void drawFrame(HDC dc, HWND h) {
    RECT r;
    GetClientRect(h, &r);
    bool square = IsZoomed(h);
    fill(dc, r, square ? bg : rule);
    if (!square) {
        InflateRect(&r, -1, -1);
        fill(dc, r, bg);
        cornerMask().forEachInnerPixel(r.right + 1, r.bottom + 1,
                                       [dc](int x, int y, COLORREF c, int) { SetPixelV(dc, x, y, c); });
    }
}
void layout() {
    int w = width(win), h = height(win), l = editLeft(), t = editTop();
    const int ew = px(max(1, w - l - 7)), eh = px(max(1, bottom() - t - 5));
    MoveWindow(edit, px(l), px(t), ew, eh, TRUE);
    clipEditor();
    finder.arrange();
    if (slide > 0)
        SetWindowPos(field, HWND_TOP, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE);
    int fieldY = fieldPos();
    MoveWindow(field, px(slide - drawerWidth() + 14), px(fieldY),
               px(editingName ? 147
                  : h < 220   ? 140
                              : 202),
               px(26), TRUE);
    paint();
}
RECT titleText{}, footerStatus{}, passBounds{};
S passMessage;
HFONT passFont;
COLORREF passColor() {
    return alpha() < 70 ? ink : accent;
}
void header(HDC dc, int w) {
    titleText = {};
    passBounds = {};
    footerStatus = {};
    // The top strip remains draggable via WM_NCHITTEST.
    if (db.mini)
        return;
    fill(dc, box(6, 38, w - 6, 39), rule);
    int l = 8, r = w - 8;
    if (pass) {
        passMessage = hot[1] ? L"穿透中 · " + db.keys[1].label() + L" 恢复" : L"穿透中 · 点击托盘图标恢复";
        SIZE extent{};
        passFont = w >= 360 ? ui : smallFont;
        auto previous = SelectObject(dc, passFont);
        GetTextExtentPoint32(dc, passMessage.c_str(), int(passMessage.size()), &extent);
        SelectObject(dc, previous);
        passBounds = box(max(8, r - dip(extent.cx) - 4), 3, r, 36);
        if (alpha() == 100)
            label(dc, passMessage, passBounds, passColor(), passFont, DT_RIGHT);
        r = dip(passBounds.left) - 4;
    } else {
        int step = min(34, (w - 84) / max(1, int(db.group[0].size() + db.group[1].size())));
        for (int side = 0; side < 2; side++) {
            int x = side ? r - int(db.group[1].size()) * step : l;
            if (side)
                r = x;
            for (auto &n : db.group[side]) {
                int id = action(n);
                S hint = labels[id];
                if (!id)
                    hint += L"  " + db.keys[2].label();
                if (id == 1 && hot[1])
                    hint += L"  " + db.keys[1].label();
                if (id == 5 && IsZoomed(win))
                    hint = L"还原";
                button(dc, hits, id, box(x, 6, x + step, 35),
                       S(1, id == 5 && IsZoomed(win) ? L'\uE923' : glyphs[id]),
                       (id == 2 && db.pin) || (!id && drawer), icons, hint);
                x += step;
            }
            if (!side)
                l = x;
        }
    }
    titleText = box(l + 5, 4, r - 3, 36);
    label(dc, db.current, titleText, ink, boldFont);
}
// EM_POSFROMCHAR at the end of text can report the previous paragraph's
// terminator. A collapsed TOM range resolves the empty paragraph itself,
// including when focus has moved to the drawer or settings.
bool insertionTop(int cp, LONG &y) {
    static constexpr IID documentId{0x8cc497c0, 0xa1df, 0x11ce, {0x80, 0x98, 0, 0xaa, 0, 0x47, 0xbe, 0x5d}};
    IUnknown *ole = nullptr;
    SendMessage(edit, EM_GETOLEINTERFACE, 0, (LPARAM)&ole);
    if (!ole)
        return false;
    ITextDocument *doc = nullptr;
    HRESULT hr = ole->QueryInterface(documentId, reinterpret_cast<void **>(&doc));
    ole->Release();
    if (FAILED(hr) || !doc)
        return false;
    ITextRange *range = nullptr;
    hr = doc->Range(cp, cp, &range);
    doc->Release();
    if (FAILED(hr) || !range)
        return false;
    LONG x = 0;
    hr = range->GetPoint(tomStart | tomClientCoord, &x, &y);
    range->Release();
    return hr == S_OK;
}
int lineTop(int index) {
    int cp = starts[index];
    POINTL p{};
    if (trailingBreak && index == int(starts.size()) - 1) {
        if (insertionTop(cp, p.y))
            return p.y;
        // Fallback for a horizontally off-screen insertion point.
        SendMessage(edit, EM_POSFROMCHAR, (WPARAM)&p, cp - 1);
        HDC dc = GetDC(edit);
        auto old = SelectObject(dc, body);
        TEXTMETRIC metrics{};
        GetTextMetrics(dc, &metrics);
        SelectObject(dc, old);
        ReleaseDC(edit, dc);
        return p.y + metrics.tmHeight;
    }
    SendMessage(edit, EM_POSFROMCHAR, (WPARAM)&p, cp);
    return p.y;
}
void drawLines(HDC dc) {
    if (!db.numbers)
        return;
    int left = leftEdge(), x = editLeft() - 6, y = editTop();
    fill(dc, box(x, top() + finder.space() + 5, x + 1, bottom() - 5), rule);
    int line = SendMessage(edit, EM_GETFIRSTVISIBLELINE, 0, 0);
    int pos = SendMessage(edit, EM_LINEINDEX, line, 0);
    int i = int(upper_bound(starts.begin(), starts.end(), pos) - starts.begin()) - 1;
    int last = SendMessage(edit, EM_LINEINDEX, line + height(win) / max(1, db.size - 2) + 5, 0);
    int saved = SaveDC(dc);
    IntersectClipRect(dc, px(left), px(y), px(x), px(bottom() - 5));
    for (int n = max(0, i); n < int(starts.size()); n++) {
        if (last >= 0 && starts[n] > last)
            break;
        int offset = lineTop(n);
        if (offset > px(bottom() - y))
            break;
        RECT r = box(left, y, x - 9, y + max(15, db.size + 4));
        r.top += offset;
        r.bottom += offset;
        label(dc, to_wstring(n + 1), r, muted, numberFont, DT_RIGHT);
    }
    RestoreDC(dc, saved);
}
void footer(HDC dc, int w, int h) {
    if (db.mini) {
        if (dirty && !db.autosave)
            label(dc, status, box(10, h - 22, w - 10, h), accent, smallFont);
        return;
    }
    int row = int(upper_bound(starts.begin(), starts.end(), caret) - starts.begin());
    S info;
    if (w >= 400)
        info += L"第 " + to_wstring(row) + L" 行，第 " + to_wstring(caret - starts[row - 1] + 1) + L" 列    ";
    if (w >= 540)
        info += L"共 " + to_wstring(starts.size()) + L" 行    ";
    if (selectedWords)
        info += to_wstring(selectedWords) + L" / ";
    info += to_wstring(words) + L" 字";
    if (w >= 320)
        info += L"    |    " + to_wstring(db.size) + L" px    " + to_wstring(alpha()) + L"%";
    fill(dc, box(6, h - 29, w - 6, h - 28), rule);
    SIZE extent{};
    auto old = SelectObject(dc, smallFont);
    GetTextExtentPoint32(dc, info.c_str(), int(info.size()), &extent);
    SelectObject(dc, old);
    footerStatus = box(16, h - 28, max(58, w - dip(extent.cx) - 22), h - 4);
    label(dc, status, footerStatus, dirty ? accent : muted, smallFont);
    label(dc, info, box(62, h - 28, w - 16, h - 4), muted, smallFont, DT_RIGHT);
}
void drawDrawer(HDC dc) {
    if (slide == 0)
        return;
    int x = slide - drawerWidth(), y = top(), b = bottom(), r = slide;
    int saved = SaveDC(dc);
    IntersectClipRect(dc, 0, px(y), px(r), px(b));
    fill(dc, box(x, y, r, b), panel);
    fill(dc, box(r - 1, y, r, b), rule);
    if (height(win) >= 220) {
        label(dc,
              editingName ? (renameTarget.empty() ? L"新建笔记" : L"重命名笔记")
                          : L"本地笔记  " + to_wstring(found.size()),
              box(x + 14, y + 6, r - 80, y + 38), ink, boldFont);
        if (!prompt.empty())
            label(dc, prompt, box(x + 103, y + 6, r - 6, y + 38), accent, smallFont, DT_RIGHT);
    }
    int fy = fieldPos();
    if (editingName && !renameTarget.empty() && height(win) >= 220)
        label(dc, L"按 Enter 确认，Esc 取消", box(x + 14, y + 42, r - 9, y + 72), muted, smallFont);
    if (editingName) {
        button(dc, hits, 12, box(r - 68, fy, r - 39, fy + 26), L"\uE73E", true, icons);
        button(dc, hits, 13, box(r - 37, fy, r - 8, fy + 26), L"\uE711", false, icons);
    } else {
        int ay = y + (height(win) < 220 ? 6 : 8);
        button(dc, hits, 10, box(r - 74, ay, r - 10, ay + 27), L"＋ 新建", true, smallFont);
    }
    fill(dc,
         box(x + 11, fy - 2,
             x + 17 +
                 (editingName         ? 147
                  : height(win) < 220 ? 140
                                      : 202),
             fy + 28),
         rule, 5);
    for (int i = first, yy = listY(); i < int(found.size()) && yy < b; i++, yy += 36) {
        if (editingName && !renameTarget.empty() && i == selected && height(win) >= 220)
            continue;
        RECT row = box(x + 9, yy, r - 10, yy + 34);
        int id = 1000 + 2 * i;
        hits.push_back({id, row, found[i]});
        bool hovered = drawer && PtInRect(&row, listPointer) && listPointer.y < px(b);
        bool active = found[i] == db.current,
             over = hovered || menuNote == found[i] || (!query.empty() && selected == i);
        if (active || over)
            fill(dc, row, active ? tint : rule, 6);
        label(dc, L"\uE7C3", box(x + 15, yy, x + 38, yy + 34), active ? accent : muted, icons, DT_CENTER);
        label(dc, found[i], box(x + 41, yy, r - 46, yy + 34), active ? accent : ink);
        if (hovered)
            button(dc, hits, id + 1, box(r - 43, yy + 3, r - 12, yy + 31), L"\uE712", false, icons);
    }
    if (int(found.size()) > pageRows() && b > listY()) {
        int span = b - listY(), thumb = max(8, span * pageRows() / int(found.size()));
        int start = listY() + first * (span - thumb) / (int(found.size()) - pageRows());
        fill(dc, box(r - 6, start, r - 3, start + thumb), muted, 2);
    }
    RestoreDC(dc, saved);
}
void drawMain(HDC dc) {
    int w = width(win), h = height(win);
    hits.clear();
    floatingButtons.clear();
    drawFrame(dc, win);
    header(dc, w);
    if (!finder.compact())
        footer(dc, w, h);
    drawLines(dc);
    drawTracks(dc);
    finder.draw(dc);
    drawDrawer(dc);
}
