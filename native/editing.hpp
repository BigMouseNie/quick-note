#pragma once
// RichEdit uses UTF-16 offsets and a single CR for each paragraph.
void replaceRange(LONG from, LONG to, const S &value, LONG a, LONG b, bool scroll) {
    SendMessage(edit, EM_STOPGROUPTYPING, 0, 0);
    SendMessage(edit, EM_SETSEL, from, to);
    SendMessage(edit, EM_REPLACESEL, TRUE, (LPARAM)value.c_str());
    SendMessage(edit, EM_SETSEL, a, b);
    SendMessage(edit, EM_STOPGROUPTYPING, 0, 0);
    if (scroll)
        SendMessage(edit, EM_SCROLLCARET, 0, 0);
    paint();
}
void FindBar::replaceInPlace(int from, int to, const S &output, int replacementSize) {
    // Translate old UTF-16 offsets through the non-overlapping replacements.
    auto mapped = [&](int cp) {
        auto it = lower_bound(matches.begin(), matches.end(), cp);
        auto n = it - matches.begin();
        if (n && cp < it[-1] + length)
            return int(it[-1] + (n - 1) * (replacementSize - length) + min(cp - it[-1], replacementSize));
        return int(cp + n * (replacementSize - length));
    };
    auto selected = selection();
    int cursor = mapped(selected.cpMax);
    POINT view = viewportPosition();
    int first = SendMessage(edit, EM_GETFIRSTVISIBLELINE, 0, 0);
    int anchor = max(0L, LONG(SendMessage(edit, EM_LINEINDEX, first, 0)));
    auto offset = charPoint(anchor).y;
    int newAnchor = mapped(anchor);
    // Hide RichEdit's temporary selection of the entire replacement range.
    SendMessage(edit, WM_SETREDRAW, FALSE, 0);
    replaceRange(from, to, output, cursor, cursor, false);
    SendMessage(edit, WM_SETREDRAW, TRUE, 0);
    if (db.wrap)
        view.y = max(0L, charPoint(newAnchor).y - charPoint(0).y - offset);
    restoreViewport(view);
    invalidate(edit);
}
int paragraph(int cp) {
    return int(upper_bound(starts.begin(), starts.end(), cp) - starts.begin()) - 1;
}
void indentLines(bool remove) {
    CHARRANGE sel{};
    SendMessage(edit, EM_EXGETSEL, 0, (LPARAM)&sel);
    LONG a = sel.cpMin, b = sel.cpMax;
    if (!remove && a == b) {
        SendMessage(edit, EM_REPLACESEL, TRUE, (LPARAM)L"\t");
        return;
    }
    S data = document(), result;
    b = min(b, LONG(data.size()));
    int firstRow = paragraph(a), lastRow = paragraph(max(a, b - 1));
    int from = starts[firstRow],
        to = lastRow + 1 < int(starts.size()) ? starts[lastRow + 1] - 1 : int(data.size());
    LONG newA = a, newB = b;
    for (int row = firstRow; row <= lastRow; ++row) {
        int pos = starts[row], next = row == lastRow ? to : starts[row + 1];
        if (remove) {
            int n = 0;
            if (data[pos] == L'\t')
                n = 1;
            else
                while (n < 4 && data[pos + n] == L' ')
                    ++n;
            newA -= clamp(int(a) - pos, 0, n);
            newB -= clamp(int(b) - pos, 0, n);
            pos += n;
        } else {
            result += L'\t';
            if (a > pos)
                ++newA;
            ++newB;
        }
        result.append(data, pos, next - pos);
    }
    if (data.compare(from, to - from, result) != 0)
        replaceRange(from, to, result, newA, newB);
}

int charAt(POINT p) {
    return int(SendMessage(edit, EM_CHARFROMPOS, 0, (LPARAM)&p));
}
// Column selection is a set of disjoint ranges, one per visual line.
// Never include the paragraph separator, even when dragging past a short line.
struct ColumnSelection {
    struct Row {
        int a, b;
        RECT area;
    };
    vector<Row> rows;
    POINT anchor{}, origin{};
    bool dragging = false;
    bool active() const { return dragging || !rows.empty(); }
    void refresh() {
        columnActive = active();
        invalidate(edit);
        paint();
        editorCaret.request();
    }
    void clear() {
        if (!active())
            return;
        dragging = false;
        rows.clear();
        selectedWords = 0;
        if (GetCapture() == edit)
            ReleaseCapture();
        refresh();
    }
    void begin(POINT p) {
        clear();
        SetFocus(edit);
        int cp = charAt(p);
        SendMessage(edit, EM_SETSEL, cp, cp);
        anchor = p;
        origin = viewportPosition();
        dragging = true;
        SetCapture(edit);
        refresh();
    }
    void moveTo(POINT p) {
        rows.clear();
        POINT scroll = viewportPosition();
        POINT start{anchor.x + origin.x - scroll.x, anchor.y + origin.y - scroll.y};
        LONG left = min(start.x, p.x), right = max(start.x, p.x);
        auto line = [](POINT pt) { return int(SendMessage(edit, EM_EXLINEFROMCHAR, 0, charAt(pt))); };
        int firstLine = line(start), lastLine = line(p);
        if (firstLine > lastLine)
            swap(firstLine, lastLine);
        for (int i = max(0, firstLine); i <= lastLine && left < right; ++i) {
            int cp = SendMessage(edit, EM_LINEINDEX, i, 0);
            if (cp < 0)
                break;
            int end = cp + int(SendMessage(edit, EM_LINELENGTH, cp, 0));
            POINT at = charPoint(cp);
            int next = SendMessage(edit, EM_LINEINDEX, i + 1, 0);
            if (next >= 0)
                end = min(end, next);
            LONG height = next >= 0 ? charPoint(next).y - at.y : 0;
            if (height <= 0)
                height =
                    i > 0 ? at.y - charPoint(SendMessage(edit, EM_LINEINDEX, i - 1, 0)).y : px(db.size + 4);
            height = max(1L, height);
            LONG y = at.y + height / 2;
            int a = clamp(charAt({left, y}), cp, end), b = clamp(charAt({right, y}), cp, end);
            if (a > b)
                swap(a, b);
            POINT lo = charPoint(a), hi = charPoint(b);
            LONG x2 = hi.y == at.y && hi.x > lo.x ? hi.x : right;
            rows.push_back(
                {a, b, {lo.x + scroll.x, at.y + scroll.y, x2 + scroll.x, at.y + height + scroll.y}});
        }
        refresh();
    }
    S text() const {
        S value, data = document();
        for (size_t i = 0; i < rows.size(); ++i) {
            if (i)
                value += L"\r\n";
            value.append(data, rows[i].a, rows[i].b - rows[i].a);
        }
        return value;
    }
    void finish() {
        dragging = false;
        if (GetCapture() == edit)
            ReleaseCapture();
        if (none_of(rows.begin(), rows.end(), [](const Row &r) { return r.a != r.b; }))
            rows.clear();
        selectedWords = rows.empty() ? 0 : countWords(text());
        refresh();
    }
    void draw(Gdiplus::Graphics &g, POINT offset) const {
        auto scroll = viewportPosition();
        Gdiplus::SolidBrush brush(
            Gdiplus::Color(90, GetRValue(accent), GetGValue(accent), GetBValue(accent)));
        for (auto &row : rows)
            if (row.a != row.b) {
                RECT r = row.area;
                OffsetRect(&r, offset.x - scroll.x, offset.y - scroll.y);
                g.FillRectangle(&brush, INT(r.left), INT(r.top), INT(r.right - r.left),
                                INT(r.bottom - r.top));
            }
    }
    bool copy() const {
        S data = text();
        SIZE_T bytes = (data.size() + 1) * sizeof(wchar_t);
        HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, bytes);
        void *ptr = mem ? GlobalLock(mem) : nullptr;
        if (!ptr) {
            if (mem)
                GlobalFree(mem);
            return false;
        }
        memcpy(ptr, data.c_str(), bytes);
        GlobalUnlock(mem);
        bool ok = false;
        if (OpenClipboard(win)) {
            ok = EmptyClipboard() && SetClipboardData(CF_UNICODETEXT, mem);
            CloseClipboard();
        }
        if (!ok)
            GlobalFree(mem);
        return ok;
    }
    void replace(const S &value) {
        if (rows.empty() || pass)
            return;
        Names parts = split(value, L'\r');
        if (parts.size() > 1 && parts.size() != rows.size()) {
            MessageBeep(MB_ICONWARNING);
            return;
        }
        S data = document(), result;
        int from = rows.front().a, pos = from;
        for (size_t i = 0; i < rows.size(); ++i) {
            result.append(data, pos, rows[i].a - pos);
            result += parts.size() == 1 ? parts.front() : parts[i];
            pos = rows[i].b;
        }
        clear();
        int after = from + int(result.size());
        replaceRange(from, pos, result, after, after);
    }
    void paste() {
        if (!OpenClipboard(win))
            return;
        HANDLE mem = GetClipboardData(CF_UNICODETEXT);
        auto ptr = mem ? static_cast<const wchar_t *>(GlobalLock(mem)) : nullptr;
        S value;
        if (ptr) {
            size_t limit = GlobalSize(mem) / sizeof(wchar_t);
            value.assign(ptr, find(ptr, ptr + limit, L'\0'));
            GlobalUnlock(mem);
        }
        CloseClipboard();
        if (value.empty())
            return;
        value = lines(value);
        value.erase(remove(value.begin(), value.end(), L'\n'), value.end());
        if (value.back() == L'\r' && count(value.begin(), value.end(), L'\r') == int(rows.size()))
            value.pop_back();
        replace(value);
    }
} column;
