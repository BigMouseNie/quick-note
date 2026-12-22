#pragma once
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
// During composition RichEdit can display preedit text before EN_CHANGE.
// Translate offsets only for painting. The saved document and selection stay untouched.
struct LineLayout {
    int anchor = compositionStart;
    int delta = anchor >= 0 ? editorLength() - indexedLength : 0;
    int position(int index) const {
        int cp = starts[index];
        return delta && cp > anchor ? max(anchor, cp + delta) : cp;
    }
    int rowAt(int cp) const {
        if (delta && cp > anchor)
            cp = max(anchor, cp - delta);
        return max(0, int(upper_bound(starts.begin(), starts.end(), cp) - starts.begin()) - 1);
    }
    int topAt(int index) const {
        int cp = position(index);
        POINTL p{};
        if (trailingBreak && index == int(starts.size()) - 1) {
            if (insertionTop(cp, p.y))
                return p.y;
            // Fallback for a horizontally off-screen insertion point.
            SendMessage(edit, EM_POSFROMCHAR, (WPARAM)&p, cp - 1);
            return p.y + editorRowHeight();
        }
        SendMessage(edit, EM_POSFROMCHAR, (WPARAM)&p, cp);
        return p.y;
    }
};
void drawLines(HDC dc, const LineLayout &rows) {
    if (!db.numbers)
        return;
    int left = leftEdge(), x = editLeft() - 6, y = editTop();
    RECT client{};
    GetClientRect(edit, &client);
    MapWindowPoints(edit, win, (POINT *)&client, 2);
    fill(dc, RECT{px(x), px(top() + finder.space() + 5), px(x + 1), client.bottom}, rule);
    int line = SendMessage(edit, EM_GETFIRSTVISIBLELINE, 0, 0);
    int pos = SendMessage(edit, EM_LINEINDEX, line, 0);
    int i = rows.rowAt(pos);
    int last = SendMessage(edit, EM_LINEINDEX, line + height(win) / max(1, db.size - 2) + 5, 0);
    int saved = SaveDC(dc);
    IntersectClipRect(dc, px(left), client.top, px(x), client.bottom);
    int previous = INT_MIN;
    for (int n = i; n < int(starts.size()); n++) {
        if (last >= 0 && rows.position(n) > last)
            break;
        int offset = rows.topAt(n);
        // RichEdit may return the same coordinate twice during reflow.
        if (offset <= previous)
            continue;
        previous = offset;
        if (offset > px(bottom() - y))
            break;
        RECT r = box(left, y, x - 9, y + max(15, db.size + 4));
        r.top += offset;
        r.bottom += offset;
        label(dc, to_wstring(n + 1), r, muted, numberFont, DT_RIGHT);
    }
    RestoreDC(dc, saved);
}
