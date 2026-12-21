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
    if (!GetScrollInfo(edit, axis, &si) || !si.nPage || (axis == SB_HORZ && db.wrap))
        return t;
    int total = si.nMax - si.nMin + 1;
    t.range = total - int(si.nPage);
    if (t.range <= 0)
        return {};
    RECT c{}, r{};
    GetClientRect(edit, &c);
    MapWindowPoints(edit, win, (POINT *)&c, 2);
    GetWindowRect(edit, &r);
    MapWindowPoints(nullptr, win, (POINT *)&r, 2);
    bool v = axis == SB_VERT;
    t.area = v ? RECT{c.right, c.top, r.right, c.bottom} : RECT{c.left, c.bottom, c.right, r.bottom};
    int span = v ? c.bottom - c.top : c.right - c.left;
    if (IsRectEmpty(&t.area) || span <= px(16))
        return {};
    t.length = min(span - 1, max(px(22), MulDiv(span, si.nPage, total)));
    t.travel = span - t.length;
    t.start = (v ? c.top : c.left) + MulDiv(t.travel, si.nPos - si.nMin, t.range);
    return t;
}
void drawTracks(HDC dc) {
    for (int axis : {SB_HORZ, SB_VERT}) {
        auto t = track(axis);
        if (!t.travel)
            continue;
        auto r = t.area;
        bool v = axis == SB_VERT;
        int mid = v ? (r.left + r.right) / 2 : (r.top + r.bottom) / 2;
        int half = px(scrolling == axis ? 3 : 2);
        r = v ? RECT{mid - half, t.start, mid + half, t.start + t.length}
              : RECT{t.start, mid - half, t.start + t.length, mid + half};
        fill(dc, r, scrolling == axis ? accent : muted, 3);
    }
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
