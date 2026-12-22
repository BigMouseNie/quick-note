#pragma once
void chooseTheme(int index);

// The list lives inside the fixed settings window. A single mouse-down
// handles opening, selection or dismissal without a nested menu loop.
struct AppearanceList {
    int id = 0, first = 0, cursor = -1;
    static constexpr int step = 25;
    RECT anchor(int control) const { return control == 9 ? box(300, 80, 492, 108) : box(205, 118, 398, 146); }
    int count() const { return int(id == 9 ? themes.size() : fonts.size()); }
    int current() const { return id == 9 ? db.theme : chosen; }
    int visible() const { return min(count(), id == 9 ? 9 : 7); }
    int startY() const { return id == 9 ? 112 : 150; }
    RECT bounds() const {
        auto r = anchor(id);
        r.top = px(startY());
        r.bottom = px(startY() + 8 + visible() * step);
        return r;
    }
    void close() {
        if (!id)
            return;
        id = first = 0;
        cursor = -1;
        invalidate(settings);
    }
    void reveal(int index) {
        cursor = clamp(index, 0, count() - 1);
        first = clamp(first, max(0, cursor - visible() + 1), cursor);
        invalidate(settings);
    }
    void toggle(int control) {
        if (id == control) {
            close();
            return;
        }
        id = control;
        first = 0;
        reveal(current());
    }
    void select(int index) {
        if (index < 0 || index >= count())
            return;
        int control = id;
        close();
        if (control == 9)
            chooseTheme(index);
        else {
            chosen = index;
            db.font = fonts[index].key;
            applyFont();
        }
        layout();
        SetTimer(win, Prefs, 80, nullptr);
    }
    int rowAt(POINT p) const {
        auto r = bounds();
        if (!PtInRect(&r, p) || (visible() < count() && p.x >= r.right - px(10)))
            return -1;
        for (int i = 0; i < visible(); ++i) {
            int y = startY() + 4 + i * step;
            if (p.y >= px(y) && p.y < px(y + step))
                return first + i;
        }
        return -1;
    }
    void scroll(int delta) {
        first = clamp(first + delta, 0, count() - visible());
        cursor = -1;
        invalidate(settings);
    }
    bool click(POINT p) {
        auto trigger = anchor(id), list = bounds();
        if (PtInRect(&trigger, p)) {
            close();
            return true;
        }
        if (!PtInRect(&list, p)) {
            close();
            return false;
        }
        int row = rowAt(p);
        if (row >= 0)
            select(row);
        else if (visible() < count() && p.x >= list.right - px(10)) {
            first = clamp(MulDiv(p.y - list.top, count(), list.bottom - list.top) - visible() / 2, 0,
                          count() - visible());
            cursor = -1;
            invalidate(settings);
        }
        return true;
    }
    bool key(int k) {
        int index = cursor < 0 ? current() : cursor;
        switch (k) {
        case VK_ESCAPE:
            close();
            break;
        case VK_TAB:
            close();
            return false;
        case VK_UP:
            reveal(index - 1);
            break;
        case VK_DOWN:
            reveal(index + 1);
            break;
        case VK_PRIOR:
            reveal(index - visible());
            break;
        case VK_NEXT:
            reveal(index + visible());
            break;
        case VK_HOME:
            reveal(0);
            break;
        case VK_END:
            reveal(count() - 1);
            break;
        case VK_RETURN:
        case VK_SPACE:
            select(index);
            break;
        default:
            return false;
        }
        return true;
    }
    void mark(HDC dc, int x, int y, COLORREF color, bool check, bool up = false) const {
        Gdiplus::Graphics g(dc);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        Gdiplus::Pen pen(colorOf(color), 1.5f * dpi / 96);
        pen.SetLineJoin(Gdiplus::LineJoinRound);
        pen.SetLineCap(Gdiplus::LineCapRound, Gdiplus::LineCapRound, Gdiplus::DashCapRound);
        int d = up ? -2 : 2;
        Gdiplus::Point points[] = {{x - px(check ? 5 : 4), y - px(check ? 0 : d)},
                                   {x - px(check ? 2 : 0), y + px(check ? 3 : d)},
                                   {x + px(check ? 5 : 4), y - px(check ? 4 : d)}};
        g.DrawLines(&pen, points, 3);
    }
    void swatch(HDC dc, RECT &r, int theme) const {
        int x = r.left + px(7), y = (r.top + r.bottom) / 2;
        Gdiplus::Graphics g(dc);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
        int sample = theme == 2 ? 0 : theme;
        Gdiplus::SolidBrush paperColor(colorOf(paletteColor(sample, 0)));
        Gdiplus::SolidBrush detail(colorOf(theme == 2 ? paletteColor(1, 0) : paletteColor(sample, 5)));
        Gdiplus::Pen border(colorOf(paletteColor(sample, 3)), 1.f);
        int radius = px(7);
        g.FillEllipse(&paperColor, x - radius, y - radius, 2 * radius, 2 * radius);
        if (theme == 2)
            g.FillPie(&detail, x - radius, y - radius, 2 * radius, 2 * radius, -90.f, 180.f);
        else
            g.FillEllipse(&detail, x - px(3), y - px(3), 2 * px(3), 2 * px(3));
        g.DrawEllipse(&border, x - radius, y - radius, 2 * radius, 2 * radius);
        r.left += px(22);
    }
    void trigger(HDC dc, int control, const S &value) const {
        auto r = anchor(control);
        options.push_back({control, r, L""});
        POINT p;
        GetCursorPos(&p);
        ScreenToClient(settings, &p);
        bool open = id == control;
        fill(dc, r, open || PtInRect(&r, p) ? accent : rule, 6);
        InflateRect(&r, -1, -1);
        fill(dc, r, open ? tint : panel, 5);
        mark(dc, r.right - px(15), (r.top + r.bottom) / 2, open ? accent : muted, false, open);
        r.left += px(10);
        r.right -= px(28);
        if (control == 9)
            swatch(dc, r, db.theme);
        label(dc, value, r, open ? accent : ink);
    }
    void draw(HDC dc) const {
        if (!id)
            return;
        auto r = bounds();
        fill(dc, r, rule, 7);
        InflateRect(&r, -1, -1);
        fill(dc, r, bg, 6);
        bool more = count() > visible();
        for (int i = 0; i < visible(); i++) {
            int n = first + i, y = startY() + 4 + i * step;
            bool active = n == current();
            RECT row{r.left + px(3), px(y), r.right - px(more ? 9 : 3), px(y + step - 1)};
            if (n == cursor || active)
                fill(dc, row, n == cursor ? tint : panel, 4);
            if (active)
                mark(dc, row.right - px(13), (row.top + row.bottom) / 2, accent, true);
            row.left += px(8);
            row.right -= px(24);
            if (id == 9)
                swatch(dc, row, n);
            label(dc, id == 9 ? themes[n] : fonts[n].title, row, active ? accent : ink);
        }
        if (more) {
            int span = r.bottom - r.top - px(10);
            int len = max(px(12), MulDiv(span, visible(), count()));
            int y = r.top + px(5) + MulDiv(span - len, first, count() - visible());
            fill(dc, {r.right - px(6), y, r.right - px(3), y + len}, muted, 2);
        }
    }
};
AppearanceList appearanceList;
