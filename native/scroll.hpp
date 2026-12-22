#pragma once
// Keep RichEdit's scroll ranges and clip its standard non-client scrollbars.
// The parent paints the tracks in the space reserved by RichEdit.
void clipEditor() {
    RECT c{};
    GetClientRect(edit, &c);
    c.left = min(c.right, LONG(px(max(0, slide - editLeft()))));
    HRGN region = CreateRectRgnIndirect(&c);
    if (finder.visible && !finder.space()) {
        RECT panel = finder.bounds();
        MapWindowPoints(win, edit, (POINT *)&panel, 2);
        auto cut = CreateRectRgnIndirect(&panel);
        CombineRgn(region, region, cut, RGN_DIFF);
        DeleteObject(cut);
    }
    auto old = CreateRectRgn(0, 0, 0, 0);
    if ((GetWindowRgn(edit, old) != ERROR && EqualRgn(old, region)) || !SetWindowRgn(edit, region, TRUE))
        DeleteObject(region);
    DeleteObject(old);
}
// Preserve full-width scroll offsets even beyond RichEdit's 16-bit EM_GETSCROLLPOS result.
POINT scrollPosition() {
    SCROLLINFO si{};
    si.cbSize = sizeof(si);
    si.fMask = SIF_POS;
    POINT p{};
    if (GetScrollInfo(edit, SB_VERT, &si))
        p.y = si.nPos;
    if (!db.wrap && GetScrollInfo(edit, SB_HORZ, &si))
        p.x = si.nPos;
    return p;
}
// The scrollbar clamps at the bottom before the last partial line is
// fully visible. Prefer the editor's pixel offset and recover high bits
// from the scrollbar on RichEdit versions with truncated coordinates.
POINT viewportPosition() {
    POINT p = scrollPosition(), actual{};
    if (SendMessage(edit, EM_GETSCROLLPOS, 0, (LPARAM)&actual)) {
        p.y += SHORT(actual.y - p.y);
        if (!db.wrap)
            p.x += SHORT(actual.x - p.x);
    }
    return p;
}
void restoreViewport(POINT target) {
    auto current = viewportPosition();
    if (current.x != target.x || current.y != target.y)
        SendMessage(edit, EM_SETSCROLLPOS, 0, (LPARAM)&target);
}
int editorRowHeight() {
    HDC dc = GetDC(edit);
    auto old = SelectObject(dc, body);
    TEXTMETRIC tm{};
    GetTextMetrics(dc, &tm);
    SelectObject(dc, old);
    ReleaseDC(edit, dc);
    return max(1L, tm.tmHeight);
}
// The native scrollbar stops at the last full page. RichEdit accepts
// pixel offsets beyond that point, so leave the final visual row at the top.
int lastRowOffset() {
    POINTL end{};
    int length = compositionStart >= 0 ? editorLength() : indexedLength;
    if (!length)
        return 0;
    SendMessage(edit, EM_POSFROMCHAR, (WPARAM)&end, length - 1);
    bool emptyLast = trailingBreak && !(compositionStart == indexedLength && length > indexedLength);
    return max(0L, viewportPosition().y + end.y + (emptyLast ? editorRowHeight() : 0));
}
POINT charPoint(int cp) {
    POINT p{};
    SendMessage(edit, EM_POSFROMCHAR, (WPARAM)&p, cp);
    return p;
}
// Resize around the top of the viewport, even when the lower edge crosses
// the last line. When wrapping changes, follow the old first visible character.
void resizeEditor(int x, int y, int w, int h, bool resizing) {
    RECT old{};
    GetWindowRect(edit, &old);
    bool widthChanged = old.right - old.left != w;
    if (!resizing || !ready || loading || (!widthChanged && old.bottom - old.top == h)) {
        MoveWindow(edit, x, y, w, h, TRUE);
        return;
    }
    POINT view = viewportPosition();
    int first = -1;
    LONG offset = 0;
    if (widthChanged && db.wrap && view.y > 0) {
        int line = SendMessage(edit, EM_GETFIRSTVISIBLELINE, 0, 0);
        first = SendMessage(edit, EM_LINEINDEX, line, 0);
        if (first >= 0)
            offset = charPoint(first).y;
    }
    MoveWindow(edit, x, y, w, h, TRUE);
    // RichEdit finishes caret scrolling on the first paint at the new size.
    UpdateWindow(edit);
    if (first >= 0)
        view.y = max(0L, viewportPosition().y + charPoint(first).y - offset);
    restoreViewport(view);
    invalidate(edit);
}
void scrollToRow(int y) {
    auto p = viewportPosition();
    p.y = clamp(y, 0, lastRowOffset());
    restoreViewport(p);
    paint();
}
bool verticalCommand(int command) {
    RECT client{};
    GetClientRect(edit, &client);
    int step = editorRowHeight(), page = max(step, int(client.bottom) - step);
    int y = viewportPosition().y;
    switch (command) {
    case SB_TOP:
        y = 0;
        break;
    case SB_BOTTOM:
        y = INT_MAX;
        break;
    case SB_LINEUP:
        y -= step;
        break;
    case SB_LINEDOWN:
        y += step;
        break;
    case SB_PAGEUP:
        y -= page;
        break;
    case SB_PAGEDOWN:
        y += page;
        break;
    default:
        return false;
    }
    scrollToRow(y);
    return true;
}
struct Track {
    RECT area{};
    int start = 0, travel = 0, length = 0, range = 0;
};
int scrolling = -1, grip = 0;
Track track(int axis) {
    Track t;
    SCROLLINFO si{};
    si.cbSize = sizeof(si);
    si.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;
    bool v = axis == SB_VERT;
    RECT c{}, r{};
    GetClientRect(edit, &c);
    if (v) {
        si.nPage = c.bottom;
        si.nMax = lastRowOffset() + c.bottom - 1;
        si.nPos = viewportPosition().y;
    } else if (db.wrap || !GetScrollInfo(edit, axis, &si))
        return t;
    if (!si.nPage)
        return t;
    int total = si.nMax - si.nMin + 1;
    t.range = total - int(si.nPage);
    if (t.range <= 0)
        return {};
    MapWindowPoints(edit, win, (POINT *)&c, 2);
    GetWindowRect(edit, &r);
    MapWindowPoints(nullptr, win, (POINT *)&r, 2);
    t.area = v ? RECT{c.right, c.top, r.right, c.bottom} : RECT{c.left, c.bottom, c.right, r.bottom};
    int span = v ? c.bottom - c.top : c.right - c.left;
    if (IsRectEmpty(&t.area) || span <= px(16))
        return {};
    t.length = min(span - 1, max(px(22), MulDiv(span, si.nPage, total)));
    t.travel = span - t.length;
    t.start = (v ? c.top : c.left) + MulDiv(t.travel, clamp(si.nPos - si.nMin, 0, t.range), t.range);
    return t;
}
void drawTracks(HDC dc) {
    for (int axis : {SB_HORZ, SB_VERT}) {
        auto t = track(axis);
        if (!t.travel)
            continue;
        auto r = t.area;
        bool v = axis == SB_VERT;
        if (!v) {
            // Keep the track and the gutter separate from the last text row.
            fill(dc, RECT{px(leftEdge() + 7), r.top, r.right, r.top + 1}, rule);
            r.top += min(LONG(px(4)), (r.bottom - r.top) / 3);
        }
        int mid = v ? (r.left + r.right) / 2 : (r.top + r.bottom) / 2;
        int half = px(scrolling == axis ? 3 : 2);
        r = v ? RECT{mid - half, t.start, mid + half, t.start + t.length}
              : RECT{t.start, mid - half, t.start + t.length, mid + half};
        fill(dc, r, scrolling == axis ? accent : muted, 3);
    }
}
void scrollWheel(int delta) {
    UINT lines = 3;
    SystemParametersInfo(SPI_GETWHEELSCROLLLINES, 0, &lines, 0);
    if (!lines)
        return;
    RECT client{};
    GetClientRect(edit, &client);
    int step = editorRowHeight();
    int page = max(1L, client.bottom - step);
    int amount = lines == WHEEL_PAGESCROLL ? page : min(page, step * int(min(lines, UINT(page))));
    static int remainder = 0;
    int pixels = remainder - delta * amount;
    remainder = pixels % WHEEL_DELTA;
    scrollToRow(viewportPosition().y + pixels / WHEEL_DELTA);
}
void dragTrack(POINT pt) {
    auto t = track(scrolling);
    if (!t.travel)
        return;
    bool v = scrolling == SB_VERT;
    int offset = (v ? pt.y - t.area.top : pt.x - t.area.left) - grip;
    POINT p = viewportPosition();
    (v ? p.y : p.x) = MulDiv(clamp(offset, 0, t.travel), t.range, t.travel);
    SendMessage(edit, EM_SETSCROLLPOS, 0, (LPARAM)&p);
    paint();
}
bool beginTrack(POINT pt) {
    if (pt.x < px(slide))
        return false;
    for (int axis : {SB_HORZ, SB_VERT}) {
        auto t = track(axis);
        if (!PtInRect(&t.area, pt))
            continue;
        scrolling = axis;
        grip = (axis == SB_VERT ? pt.y : pt.x) - t.start;
        SetCapture(win);
        if (grip < 0 || grip >= t.length) {
            grip = t.length / 2;
            dragTrack(pt);
        }
        paint();
        return true;
    }
    return false;
}
