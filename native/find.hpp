#pragma once
void replaceRange(LONG from, LONG to, const S &value, LONG a, LONG b, bool scroll = true);
struct FindBar {
    HWND surface{};
    static LRESULT CALLBACK panelProc(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
    enum Command { Case = 40, Whole, Previous, Next, Expand, Close, Replace, All };
    bool visible = false, expanded = false, sensitive = false, whole = false, busy = false;
    vector<int> matches;
    int length = 0, current = -1;
    int rowHeight() const { return height(win) < 200 ? 29 : 34; }
    bool reserve = false;
    int panelHeight() const { return rowHeight() * (expanded ? 2 : 1) + 6; }
    int space() const { return visible && (width(win) < 480 || reserve) ? panelHeight() + 4 : 0; }
    static bool wordChar(wchar_t c) {
        if (c == L'_')
            return true;
        WORD type = 0;
        GetStringTypeW(CT_CTYPE1, &c, 1, &type);
        if (type & (C1_ALPHA | C1_DIGIT))
            return true;
        GetStringTypeW(CT_CTYPE3, &c, 1, &type);
        return (type & (C3_NONSPACING | C3_VOWELMARK)) != 0;
    }
    bool compact() const { return visible && height(win) < 190; }
    bool input() const { return GetFocus() == findInput || GetFocus() == replaceInput; }
    CHARRANGE selection() const {
        CHARRANGE range{};
        SendMessage(edit, EM_EXGETSEL, 0, (LPARAM)&range);
        return range;
    }
    bool highlighting() const { return visible && !matches.empty() && !busy; }
    void scan(S data) {
        invalidate(edit);
        matches.clear();
        current = -1;
        S query = text(findInput);
        length = int(query.size());
        if (!length)
            return;
        if (!sensitive) {
            CharLowerBuffW(data.data(), DWORD(data.size()));
            CharLowerBuffW(query.data(), DWORD(query.size()));
        }
        for (size_t i = 0; (i = data.find(query, i)) != S::npos;) {
            size_t end = i + query.size();
            if (whole && ((i && wordChar(data[i - 1])) || (end < data.size() && wordChar(data[end])))) {
                ++i;
                continue;
            }
            matches.push_back(int(i));
            i = end;
        }
    }
    void syncSelection() {
        if (!visible || busy)
            return;
        auto r = selection();
        auto it = lower_bound(matches.begin(), matches.end(), r.cpMin);
        int old = current;
        current = it != matches.end() && *it == r.cpMin && r.cpMax - r.cpMin == length
                      ? int(it - matches.begin())
                      : -1;
        if (old != current)
            invalidate(edit);
    }
    void reveal(bool center = false);
    void seek(int start, bool backwards = false, bool center = false) {
        if (!matches.empty()) {
            auto it = lower_bound(matches.begin(), matches.end(), start);
            if (backwards)
                it = prev(it == matches.begin() ? matches.end() : it);
            else if (it == matches.end())
                it = matches.begin();
            current = int(it - matches.begin());
            SendMessage(edit, EM_SETSEL, *it, *it + length);
            SendMessage(edit, EM_SCROLLCARET, 0, 0);
            reveal(center);
            invalidate(edit);
        }
        paint();
    }
    void changed() {
        if (!visible || busy)
            return;
        auto r = selection();
        bool hadMatch = current >= 0;
        scan(GetWindowTextLength(findInput) ? document() : S{});
        if (hadMatch && matches.empty())
            SendMessage(edit, EM_SETSEL, r.cpMin, r.cpMin);
        seek(r.cpMin);
    }
    void close() {
        if (!visible)
            return;
        visible = expanded = reserve = false;
        invalidate(edit);
        vector<int>().swap(matches);
        current = -1;
        ShowWindow(surface, SW_HIDE);
        ShowWindow(findInput, SW_HIDE);
        ShowWindow(replaceInput, SW_HIDE);
        layout();
        if (!pass)
            SetFocus(edit);
    }
    void open(bool replace) {
        auto r = selection();
        S selected;
        if (GetFocus() == edit && r.cpMax > r.cpMin && r.cpMax - r.cpMin <= 1024) {
            selected = document().substr(r.cpMin, r.cpMax - r.cpMin);
            if (selected.find_first_of(L"\r\n") != S::npos)
                selected.clear();
        }
        busy = true;
        if (!selected.empty())
            SetWindowText(findInput, selected.c_str());
        visible = true;
        expanded = expanded || replace;
        layout();
        ShowWindow(findInput, SW_SHOW);
        if (expanded)
            ShowWindow(replaceInput, SW_SHOW);
        busy = false;
        // Opening the bar highlights the existing selection without navigating.
        scan(GetWindowTextLength(findInput) ? document() : S{});
        syncSelection();
        HWND target = replace && length ? replaceInput : findInput;
        SetFocus(target);
        SendMessage(target, EM_SETSEL, 0, -1);
    }
    void replaceInPlace(int from, int to, const S &output, int replacementSize);
    S resultCount() const {
        return length ? to_wstring(current + 1) + L"/" + to_wstring(matches.size()) : S{};
    }
    void replace(bool all) {
        if (matches.empty() || pass)
            return;
        syncSelection();
        if (!all && current < 0) {
            seek(selection().cpMin);
            return;
        }
        S value = text(replaceInput);
        int count = all ? int(matches.size()) : 1;
        int from = all ? matches.front() : matches[current],
            to = all ? matches.back() + length : from + length;
        S output;
        if (all) {
            S data = document();
            long long size = int(data.size()) + 1LL * count * (int(value.size()) - length);
            if (size > 0x7ffffffe || size < 0) {
                warn(L"替换后的笔记过长。");
                return;
            }
            output.reserve(size - int(data.size()) + to - from);
            int last = from;
            for (int cp : matches) {
                output.append(data, last, cp - last);
                output += value;
                last = cp + length;
            }
        } else
            output = value;
        int after = from + int(output.size());
        busy = true;
        if (all)
            replaceInPlace(from, to, output, int(value.size()));
        else
            replaceRange(from, to, output, after, after);
        busy = false;
        scan(GetWindowTextLength(findInput) ? document() : S{});
        if (all) {
            syncSelection();
            paint();
            UpdateWindow(win);
            UpdateWindow(surface);
        } else
            seek(after);
    }
    void invoke(int id) {
        auto r = selection();
        switch (id) {
        case Case:
            sensitive = !sensitive;
            changed();
            break;
        case Whole:
            whole = !whole;
            changed();
            break;
        case Previous:
            seek(r.cpMin, true, true);
            break;
        case Next:
            seek(r.cpMax, false, true);
            break;
        case Expand:
            expanded = !expanded;
            layout();
            reveal();
            ShowWindow(replaceInput, expanded ? SW_SHOW : SW_HIDE);
            SetFocus(expanded ? replaceInput : findInput);
            break;
        case Close:
            close();
            break;
        case Replace:
        case All:
            replace(id == All);
            break;
        }
    }
    // All coordinates below are logical units relative to the main window.
    struct Geometry {
        int right = width(win) - 10, left = max(8, right - clamp(width(win) * 4 / 5, 244, 366)),
            y = top() + 3;
        bool narrow = right - left < 310;
        int unit = narrow ? 21 : 25;
        int start = left + (narrow ? 19 : 23);
        int end = right - 5 - 3 * unit - (narrow ? 36 : 76);
        int fieldEnd = end - 2 * unit;
    };
    RECT bounds() const {
        if (!visible)
            return {};
        Geometry g;
        return box(g.left, g.y, g.right, g.y + panelHeight());
    }
    void arrange() {
        if (!visible)
            return;
        Geometry g;
        RECT area = bounds();
        SetWindowPos(surface, HWND_TOP, area.left, area.top, area.right - area.left, area.bottom - area.top,
                     SWP_NOACTIVATE | SWP_SHOWWINDOW);
        int y = g.y + 3 + (rowHeight() - 22) / 2;
        auto place = [&](HWND h, int top, int right) {
            SetWindowPos(h, HWND_TOP, px(g.start + 4), px(top), px(right - g.start - 7), px(22),
                         SWP_NOACTIVATE);
        };
        place(findInput, y, g.fieldEnd);
        place(replaceInput, y + rowHeight(), g.end);
    }
    void draw(HDC dc, bool registerHits = true) {
        if (!visible)
            return;
        Geometry g;
        RECT panelRect = bounds();
        fill(dc, panelRect, rule, 7);
        InflateRect(&panelRect, -1, -1);
        fill(dc, panelRect, panel, 6);
        int y = g.y + 3 + (rowHeight() - 26) / 2;
        auto btn = [&](int id, int left, int right, S name, S hint, bool active = false,
                       HFONT face = nullptr) {
            button(dc, hits, id, box(left, y + 1, right, y + 25), name, active, face ? face : smallFont, hint,
                   registerHits);
        };
        auto frame = [&](HWND input) {
            fill(dc, box(g.start, y, g.end, y + 26), GetFocus() == input ? accent : rule, 4);
            fill(dc, box(g.start + 1, y + 1, g.end - 1, y + 25), bg, 3);
        };
        btn(Expand, g.left + 2, g.start - 1, expanded ? L"\uE70D" : L"\uE76C", L"展开或收起替换  Ctrl + H",
            false, icons);
        frame(findInput);
        btn(Case, g.fieldEnd, g.end - g.unit - 1, L"Aa", L"区分大小写", sensitive);
        btn(Whole, g.end - g.unit, g.end - 1, L"ab", L"全字匹配", whole);
        int mid = g.end - g.unit / 2;
        fill(dc, box(mid - 7, y + 21, mid + 6, y + 22), whole ? accent : ink);
        S count = resultCount();
        int x = g.right - 5 - 3 * g.unit;
        label(dc, count, box(g.end + 1, y, x - 1, y + 26), matches.empty() ? muted : ink, smallFont,
              DT_CENTER);
        btn(Previous, x, x + g.unit, L"\uE74A", L"上一个  ↑ / Shift + Enter", false, icons);
        btn(Next, x + g.unit, x + 2 * g.unit, L"\uE74B", L"下一个  ↓ / Enter", false, icons);
        btn(Close, x + 2 * g.unit, g.right - 5, L"\uE711", L"关闭查找  Esc", false, icons);
        if (expanded) {
            y += rowHeight();
            frame(replaceInput);
            int split = g.end + (g.narrow ? 36 : 48);
            btn(Replace, g.end + 2, split, L"替换", L"替换当前匹配项");
            btn(All, split, g.right - 5, L"全部替换", L"替换当前笔记内的所有匹配项");
        }
    }
} finder;

// A sibling above RichEdit keeps scrolling and selection repaints out of the bar.
// Mouse hit testing stays with the existing main-window buttons and input controls.
LRESULT CALLBACK FindBar::panelProc(HWND h, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR) {
    if (msg == WM_NCHITTEST)
        return HTTRANSPARENT;
    if (msg == WM_ERASEBKGND)
        return TRUE;
    if (msg == WM_PAINT) {
        PAINTSTRUCT ps{};
        HDC target = BeginPaint(h, &ps);
        RECT r = finder.bounds();
        int w = r.right - r.left, height = r.bottom - r.top;
        if (w > 0 && height > 0) {
            HDC dc = CreateCompatibleDC(target);
            HBITMAP bitmap = CreateCompatibleBitmap(target, w, height);
            auto old = SelectObject(dc, bitmap);
            SetViewportOrgEx(dc, -r.left, -r.top, nullptr);
            fill(dc, r, bg);
            finder.draw(dc, false);
            BitBlt(target, 0, 0, w, height, dc, r.left, r.top, SRCCOPY);
            SelectObject(dc, old);
            DeleteObject(bitmap);
            DeleteDC(dc);
        }
        EndPaint(h, &ps);
        return 0;
    }
    return DefSubclassProc(h, msg, wp, lp);
}
