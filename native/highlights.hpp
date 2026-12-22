#pragma once
// Visit only the visible slices of matching UTF-16 ranges. A visual line
// can begin inside a match and an unwrapped line may span many screens.
template <class Fn> void visibleMatches(Fn visit) {
    if (!finder.highlighting())
        return;
    RECT client{};
    GetClientRect(edit, &client);
    if (IsRectEmpty(&client))
        return;
    int normalHeight = editorRowHeight();
    const auto &hits = finder.matches;
    int line = max(0, int(SendMessage(edit, EM_GETFIRSTVISIBLELINE, 0, 0)) - 1);
    for (;; ++line) {
        int first = SendMessage(edit, EM_LINEINDEX, line, 0);
        if (first < 0 || first >= hits.back() + finder.length)
            break;
        POINT start = charPoint(first);
        if (start.y >= client.bottom)
            break;
        int next = SendMessage(edit, EM_LINEINDEX, line + 1, 0);
        LONG bottom = next < 0 ? start.y + normalHeight : charPoint(next).y;
        if (bottom <= start.y)
            bottom = start.y + normalHeight;
        if (bottom <= 0)
            continue;
        LONG y = (max(0L, start.y) + min(bottom, client.bottom) - 1) / 2;
        int left = first, right = next < 0 ? INT_MAX : next;
        if (!db.wrap) {
            left = max(first, charAt({0, y}) - 1);
            right = min(right, charAt({client.right - 1, y}) + 2);
        }
        auto it = lower_bound(hits.begin(), hits.end(), left - finder.length + 1);
        for (; it != hits.end() && *it < right; ++it) {
            int a = max(*it, first), b = *it + finder.length;
            POINT lo = charPoint(a);
            LONG end = client.right;
            if (next < 0 || b < next)
                end = charPoint(b).x;
            RECT area{min(lo.x, end), start.y, max(lo.x, end), bottom};
            if (IntersectRect(&area, &area, &client))
                visit(area, it - hits.begin() == finder.current);
        }
    }
}
void drawMatches(Gdiplus::Graphics &graphics, POINT origin) {
    if (!finder.highlighting())
        return;
    auto color = [](int opacity) {
        return Gdiplus::Color(opacity, GetRValue(accent), GetGValue(accent), GetBValue(accent));
    };
    Gdiplus::SolidBrush faint(color(alpha() < 100 ? 75 : 49)), strong(color(102)), underline(color(255));
    visibleMatches([&](RECT r, bool current) {
        OffsetRect(&r, origin.x, origin.y);
        int width = r.right - r.left, height = r.bottom - r.top;
        graphics.FillRectangle(current ? &strong : &faint, int(r.left), int(r.top), width, height);
        if (current) {
            int size = min(height, px(2));
            graphics.FillRectangle(&underline, int(r.left), int(r.bottom) - size, width, size);
        }
    });
}
