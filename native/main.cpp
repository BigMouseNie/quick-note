#define NOMINMAX
#define _WIN32_WINNT 0x0A00
#include "store.hpp"
#include <windowsx.h>
#include <richedit.h>
#include <tom.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shlobj.h>
#include <memory>
#include <fstream>
#include <gdiplus.h>

namespace qn {
Store db;
HINSTANCE app;
HWND win, edit, field, findInput, replaceInput, settings, overlay, tooltip;
HICON icon;
HFONT ui, smallFont, boldFont, titleFont, icons, body, numberFont, trayFont, trayKeyFont;
int digitWidth = 9;
bool trailingBreak = false, columnActive = false;
HBRUSH paper, soft;
int dpi = 96;
int px(int v) {
    return MulDiv(v, dpi, 96);
}
int dip(int v) {
    return MulDiv(v, 96, dpi);
}
RECT box(int l, int t, int r, int b) {
    return {px(l), px(t), px(r), px(b)};
}
int width(HWND h) {
    RECT r{};
    GetClientRect(h, &r);
    return dip(r.right);
}
int height(HWND h) {
    RECT r{};
    GetClientRect(h, &r);
    return dip(r.bottom);
}
S text(HWND h) {
    int n = GetWindowTextLength(h);
    S s(n + 1, 0);
    int got = GetWindowText(h, s.data(), n + 1);
    if (got == 0 && n)
        throw runtime_error("window text");
    s.resize(got);
    return s;
}
const Names themes = {L"晴空白", L"石墨黑", L"跟随系统", L"薄荷绿", L"樱花粉",
                      L"暖羊皮", L"深海蓝", L"暮光紫",   L"松林夜"};
const Names labels = {L"笔记管理", L"穿透", L"置顶", L"设置", L"最小化", L"最大化", L"关闭", L"极简模式"};
const wchar_t glyphs[] = L"\uE8A0\uE7C9\uE718\uE713\uE921\uE922\uE8BB\u2744";
COLORREF bg, ink, panel, rule, muted, accent, tint, onAccent;
const wchar_t *runKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
const wchar_t *runName = L"QuickNoteDesktop";
S executable, regCmd;
bool testing = false, diag = false, ready = false, dirty = false, loading = false, pass = false,
     drawer = false, editingName = false;
bool hot[2]{};
bool deferredMax = false;
int hotId[2] = {1, 3}, slide = 0, first = 0, selected = 0, hover = -1, settingPage = 0, record = -1;
Names found, cycle;
S renameTarget, status, query, prompt;
vector<int> starts{0};
int words = 0, selectedWords = 0, caret = 0, focusAction = -1;
S toolText;
UINT taskbar;
constexpr UINT trayMsg = WM_APP + 1, refreshMsg = WM_APP + 2;
NOTIFYICONDATA tray{};
enum Timer { Autosave = 1, Prefs, Animate, Search, Flash, CaretBlink };
void invalidate(HWND h) {
    if (h)
        InvalidateRect(h, nullptr, FALSE);
}
void paint() {
    invalidate(win);
}
void warn(const S &message) {
    if (!testing)
        MessageBox(settings ? settings : win, message.c_str(), L"QuickNote", MB_OK | MB_ICONWARNING);
}
HFONT font(const S &name, int size, int weight = 400) {
    return CreateFont(-px(size), 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0,
                      name.c_str());
}
Gdiplus::Color colorOf(COLORREF c) {
    return Gdiplus::Color(GetRValue(c), GetGValue(c), GetBValue(c));
}
void roundedPath(Gdiplus::GraphicsPath &p, float x, float y, float w, float h, float radius) {
    float d = min(min(w, h), radius * 2);
    p.StartFigure();
    p.AddArc(x, y, d, d, 180.f, 90.f);
    p.AddArc(x + w - d, y, d, d, 270.f, 90.f);
    p.AddArc(x + w - d, y + h - d, d, d, 0.f, 90.f);
    p.AddArc(x, y + h - d, d, d, 90.f, 90.f);
    p.CloseFigure();
}
void fill(HDC dc, RECT r, COLORREF c, int radius = 0) {
    if (IsRectEmpty(&r))
        return;
    if (radius) {
        Gdiplus::Graphics g(dc);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
        Gdiplus::SolidBrush brush(colorOf(c));
        Gdiplus::GraphicsPath p;
        roundedPath(p, r.left, r.top, r.right - r.left, r.bottom - r.top, px(radius));
        g.FillPath(&brush, &p);
    } else {
        SetDCBrushColor(dc, c);
        FillRect(dc, &r, (HBRUSH)GetStockObject(DC_BRUSH));
    }
}
void label(HDC dc, const S &s, RECT r, COLORREF c, HFONT f = nullptr, UINT align = DT_LEFT) {
    auto old = SelectObject(dc, f ? f : ui);
    SetTextColor(dc, c);
    SetBkMode(dc, TRANSPARENT);
    DrawText(dc, s.c_str(), int(s.size()), &r,
             align | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
    SelectObject(dc, old);
}
#include "icons.hpp"
int alpha();
struct HeaderButton {
    int id;
    RECT rect;
    COLORREF foreground, background;
    wchar_t glyph;
};
vector<HeaderButton> floatingButtons;
void drawIcon(Gdiplus::Graphics &g, int id, RECT r, COLORREF c, wchar_t glyph) {
    g.ResetTransform();
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
    float size = min(float(px(id == 6 ? 21 : id == 5 ? 16 : 18)), float(r.right - r.left - 2));
    if (size <= 0)
        return;
    g.TranslateTransform((r.left + r.right - size) / 2, (r.top + r.bottom - size) / 2);
    g.ScaleTransform(size / 24, size / 24);
    Gdiplus::Pen pen(colorOf(c), id == 6 ? 1.65f : id >= 4 ? 1.9f : 1.8f);
    pen.SetLineJoin(Gdiplus::LineJoinRound);
    pen.SetLineCap(Gdiplus::LineCapRound, Gdiplus::LineCapRound, Gdiplus::DashCapRound);
    Gdiplus::GraphicsPath p;
    iconPath(p, glyph == L'\uE923' ? 10 : id);
    g.DrawPath(&pen, &p);
}
void titleIcon(HDC dc, int id, RECT r, COLORREF c, wchar_t glyph) {
    Gdiplus::Graphics g(dc);
    drawIcon(g, id, r, c, glyph);
}
struct Hit {
    int id;
    RECT r;
    S hint;
};
vector<Hit> hits, options;
POINT listPointer{-1, -1};
int clickedTitle = -1;
void button(HDC dc, vector<Hit> &out, int id, RECT r, S title, bool active = false, HFONT face = nullptr,
            S hint = L"", bool registerHit = true) {
    if (registerHit)
        out.push_back({id, r, hint});
    POINT p;
    GetCursorPos(&p);
    ScreenToClient(&out == &hits ? win : settings, &p);
    bool over = PtInRect(&r, p);
    // Title-bar toggles indicate state with their stroke colour only.
    // The transient hover fill is shared by both opacity paths.
    if (&out == &hits && id >= 0 && id < actionCount && face == icons && !title.empty()) {
        COLORREF stroke = active ? accent : ink;
        bool hovering = hover == id && clickedTitle != id && IsWindowEnabled(win) && !pass;
        if (alpha() < 100 && overlay)
            floatingButtons.push_back({id, r, stroke, hovering ? rule : CLR_INVALID, title[0]});
        else {
            if (hovering)
                fill(dc, r, rule, 5);
            titleIcon(dc, id, r, stroke, title[0]);
        }
        return;
    }
    if (active || over)
        fill(dc, r, active ? tint : rule, 5);
    if (&out == &options && id == 0 && face == icons)
        titleIcon(dc, 6, r, ink, 0);
    else if (face == icons && !title.empty() && (&out == &options && id >= 100 && id < 100 + actionCount))
        titleIcon(dc, id % 100, r, active ? accent : ink, title[0]);
    else
        label(dc, title, r, active ? accent : ink, face, DT_CENTER);
}
int findHit(const vector<Hit> &items, POINT p) {
    for (auto i = items.rbegin(); i != items.rend(); i++)
        if (PtInRect(&i->r, p))
            return i->id;
    return -1;
}
int action(const S &a) {
    return int(find(actions.begin(), actions.end(), a) - actions.begin());
}
void setTip(HWND h, int id) {
    if (!tooltip)
        return;
    TOOLINFO info{};
    info.cbSize = sizeof(info);
    info.hwnd = h;
    info.uId = 1;
    SendMessage(tooltip, TTM_DELTOOL, 0, (LPARAM)&info);
    for (auto &item : hits)
        if (item.id == id && !item.hint.empty()) {
            toolText = item.hint;
            info.rect = item.r;
            info.uFlags = TTF_SUBCLASS;
            info.lpszText = toolText.data();
            SendMessage(tooltip, TTM_ADDTOOL, 0, (LPARAM)&info);
            break;
        }
}
#include "corners.hpp"
RECT findBounds();
#include "caret.hpp"
COLORREF paletteColor(int t, int slot) {
    static const int colors[][8] = {
        {0xFFFFFF, 0x192333, 0xF4F7FC, 0xDBE4F0, 0x586880, 0x095FCF, 0xE1EDFF, 0xFFFFFF},
        {0x202329, 0xECF1FA, 0x292D35, 0x404854, 0xB0BDCF, 0x91BCFF, 0x303F59, 0x10213A},
        {},
        {0xF5FCF9, 0x14362F, 0xE5F5EF, 0xC3E2D5, 0x456A60, 0x00745B, 0xC8EDDF, 0xFFFFFF},
        {0xFFF9FB, 0x442538, 0xFBEAF1, 0xEBCFDB, 0x80566A, 0xAC3266, 0xFAD3E4, 0xFFFFFF},
        {0xFFF8E8, 0x402E1B, 0xF7EBD3, 0xE6D4B6, 0x786044, 0x965212, 0xF5DFB4, 0xFFFFFF},
        {0x101E32, 0xE4F4FF, 0x162942, 0x284863, 0x9EBFD9, 0x62D5FF, 0x1C415D, 0x07283B},
        {0x241D34, 0xF6EFFF, 0x312642, 0x4D4064, 0xC6B4DC, 0xCDA6FF, 0x493462, 0x2B123C},
        {0x132721, 0xE6F6EB, 0x1A342B, 0x305444, 0xA7C7B9, 0x76E0AA, 0x234D3D, 0x0B3021}};
    int c = colors[t][slot];
    return RGB(c >> 16, c >> 8, c);
}
void palette() {
    int t = db.theme;
    if (t == 2) {
        DWORD light = 1, n = sizeof(light);
        RegGetValue(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                    L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &light, &n);
        t = light ? 0 : 1;
    }
    COLORREF *values[] = {&bg, &ink, &panel, &rule, &muted, &accent, &tint, &onAccent};
    for (int i = 0; i < 8; i++) {
        *values[i] = paletteColor(t, i);
    }
    DeleteObject(paper);
    DeleteObject(soft);
    paper = CreateSolidBrush(bg);
    soft = CreateSolidBrush(panel);
    if (ready) {
        editorCaret.request();
        mainEdges.update(win);
        if (settings)
            settingsEdges.update(settings);
    }
}
struct Face {
    S key, name, title;
};
vector<Face> fonts;
int chosen = 0;
int CALLBACK foundFont(const LOGFONTW *, const TEXTMETRICW *, DWORD, LPARAM value) {
    *reinterpret_cast<bool *>(value) = true;
    return 0;
}
bool available(S name) {
    LOGFONT lf{};
    lf.lfCharSet = DEFAULT_CHARSET;
    lstrcpyn(lf.lfFaceName, name.c_str(), LF_FACESIZE);
    bool yes = false;
    auto dc = GetDC(nullptr);
    EnumFontFamiliesEx(dc, &lf, foundFont, (LPARAM)&yes, 0);
    ReleaseDC(nullptr, dc);
    return yes;
}
#include "fonts.hpp"
void saveConfig() {
    if (!ready)
        return;
    try {
        db.config();
    } catch (...) {
        status = L"设置未保存";
        paint();
    }
}
int countWords(const S &s) {
    int n = 0;
    for (auto c : s)
        if (!iswspace(c) && c != 0x3000 && c != 0xa0 && !IS_LOW_SURROGATE(c))
            ++n;
    return n;
}
int indexedLength = 0, compositionStart = -1;
int editorLength() {
    GETTEXTLENGTHEX count{GTL_NUMCHARS | GTL_PRECISE, 1200};
    auto n = SendMessage(edit, EM_GETTEXTLENGTHEX, (WPARAM)&count, 0);
    if (n < 0)
        throw runtime_error("length");
    return int(n);
}
S document() {
    int n = editorLength();
    S data(n + 1, 0);
    GETTEXTEX get{DWORD((n + 1) * 2), GT_DEFAULT, 1200, nullptr, nullptr};
    auto copied = SendMessage(edit, EM_GETTEXTEX, (WPARAM)&get, (LPARAM)data.data());
    if (copied != n)
        throw runtime_error("incomplete");
    data.resize(n);
    return data;
}
S stats() {
    auto s = document();
    words = countWords(s);
    indexedLength = int(s.size());
    starts.assign(1, 0);
    trailingBreak = !s.empty() && (s.back() == L'\r' || s.back() == L'\n');
    for (size_t i = 0; i < s.size(); i++)
        if (s[i] == '\r' || s[i] == '\n')
            starts.push_back(int(i + 1));
    paint();
    return s;
}
void layout(bool resizing = false);
bool save() {
    KillTimer(win, Autosave);
    if (!dirty)
        return true;
    try {
        bool conflict = db.persist(lines(document()));
        dirty = false;
        if (db.mini)
            layout();
        status = conflict ? L"已另存恢复副本" : L"✓ 已保存到本地";
        if (conflict) {
            saveConfig();
            warn(L"原文件已变更或移走，已保存为 " + db.current);
        }
        paint();
        return true;
    } catch (...) {
        status = L"保存失败";
        warn(L"无法保存，请检查文件权限和可用空间。");
        paint();
        return false;
    }
}
int top();
#include "find.hpp"
RECT findBounds() {
    return finder.bounds();
}
void setDrawer(bool show);
bool load(S name) {
    if (!save())
        return false;
    try {
        S data = readFile(db.dir / name);
        finder.close();
        S normalized = lines(data);
        loading = true;
        SETTEXTEX set{ST_DEFAULT, 1200};
        SendMessage(edit, EM_SETTEXTEX, (WPARAM)&set, (LPARAM)normalized.c_str());
        if (lines(document()) != normalized) {
            SendMessage(edit, EM_SETTEXTEX, (WPARAM)&set, (LPARAM)db.original.c_str());
            loading = false;
            throw runtime_error("truncation");
        }
        SendMessage(edit, EM_EMPTYUNDOBUFFER, 0, 0);
        CHARRANGE cr{-1, -1};
        SendMessage(edit, EM_EXSETSEL, 0, (LPARAM)&cr);
        SendMessage(edit, EM_SCROLLCARET, 0, 0);
        db.original = move(data);
        db.select(name);
        dirty = loading = false;
        status = L"✓ 已保存到本地";
        stats();
        saveConfig();
        setDrawer(false);
        return true;
    } catch (...) {
        loading = false;
        warn(L"无法完整读取 UTF-8 笔记：" + name);
        return false;
    }
}
void refresh() {
    try {
        found = db.list(query);
        S filter = lower(trim(query));
        if (dirty && !filter.empty()) {
            found.erase(remove(found.begin(), found.end(), db.current), found.end());
            if (lower(db.current).find(filter) != S::npos || lower(document()).find(filter) != S::npos)
                found.insert(found.begin(), db.current);
        }
    } catch (...) {
        warn(L"读取笔记目录失败");
    }
    selected = first = 0;
    paint();
}
int top() {
    return db.mini ? (db.miniSnow ? 24 : 16) : 39;
}
int bottom() {
    if (finder.compact())
        return height(win) - 5;
    return height(win) - (db.mini ? (dirty && !db.autosave ? 22 : 6) : 29);
}
int drawerWidth() {
    return 232;
}
int listY() {
    return top() + (height(win) < 220 ? 42 : 86);
}
int pageRows() {
    return max(1, (bottom() - listY()) / 36);
}
const wchar_t *fieldHint() {
    return editingName ? L"输入笔记名" : L"搜索标题或正文";
}
void syncFieldHint() {
    // Below 100% the hint is drawn once on the per-pixel ink layer.
    SendMessage(field, EM_SETCUEBANNER, TRUE, (LPARAM)(alpha() == 100 ? fieldHint() : L""));
    invalidate(field);
}
void setDrawer(bool show) {
    if (show)
        finder.close();
    drawer = show;
    listPointer = {-1, -1};
    editingName = false;
    renameTarget.clear();
    prompt.clear();
    query.clear();
    SetWindowText(field, L"");
    syncFieldHint();
    if (show) {
        refresh();
        ShowWindow(field, SW_SHOW);
        SetFocus(field);
    } else {
        ShowWindow(field, SW_HIDE);
        if (!pass)
            SetFocus(edit);
    }
    if (slide != (show ? drawerWidth() : 0))
        SetTimer(win, Animate, 12, nullptr);
    layout();
    paint();
}
void beginName(S from = {}) {
    if (!drawer)
        setDrawer(true);
    if (!from.empty()) {
        auto item = find(found.begin(), found.end(), from);
        if (item == found.end()) {
            query.clear();
            refresh();
            item = find(found.begin(), found.end(), from);
        }
        if (item == found.end())
            return;
        selected = int(item - found.begin());
        first = clamp(first, max(0, selected - pageRows() + 1), selected);
    }
    renameTarget = from;
    editingName = true;
    syncFieldHint();
    prompt.clear();
    S stem = from.empty() ? db.unique(L"未命名") : from;
    stem.resize(stem.size() - 4);
    SetWindowText(field, stem.c_str());
    SetFocus(field);
    SendMessage(field, EM_SETSEL, 0, -1);
    layout();
    paint();
}
void cancelName() {
    editingName = false;
    renameTarget.clear();
    prompt.clear();
    syncFieldHint();
    SetWindowText(field, query.c_str());
    layout();
    SetFocus(field);
    paint();
}
void confirm() {
    S name = trim(text(field));
    if (name.size() >= 4 && lower(name.substr(name.size() - 4)) == L".txt")
        name = trim(name.substr(0, name.size() - 4));
    if (!safeName(name) || name.size() > 251) {
        prompt = L"名称无效";
        paint();
        return;
    }
    name += L".txt";
    try {
        if (renameTarget.empty()) {
            if (!save())
                return;
            writeFile(db.dir / name, {}, false);
            load(name);
        } else {
            if (name != renameTarget && !MoveFile((db.dir / renameTarget).c_str(), (db.dir / name).c_str()))
                throw runtime_error("rename");
            if (db.current == renameTarget)
                db.current = name;
            for (auto &n : db.recent)
                if (n == renameTarget)
                    n = name;
            cancelName();
            refresh();
            saveConfig();
        }
    } catch (...) {
        prompt = L"重名或无法写入";
        SetFocus(field);
        paint();
    }
}

S menuNote;
#include "paint.hpp"
#include "editing.hpp"
#include "highlights.hpp"
void FindBar::reveal(bool center) {
    if (!visible || current < 0)
        return;
    if (center) {
        RECT client{};
        GetClientRect(edit, &client);
        int middle = max(0L, (client.bottom - editorRowHeight()) / 2);
        auto start = charPoint(matches[current]);
        // Relative character positions stay valid even while the native scrollbar
        // still reports the old document length after a large replacement.
        scrollToRow(start.y - charPoint(0).y - middle);
    }
    if (space())
        return;
    RECT panel = bounds();
    auto covered = [&]() {
        int cp = matches[current];
        POINT a = charPoint(cp), b = charPoint(cp + length);
        MapWindowPoints(edit, win, &a, 1);
        MapWindowPoints(edit, win, &b, 1);
        return a.y < panel.bottom && (b.y != a.y || max(a.x, b.x) > panel.left);
    };
    if (!covered())
        return;
    POINT pos = viewportPosition();
    pos.y = max(0L, pos.y - (panel.bottom - px(top())));
    SendMessage(edit, EM_SETSCROLLPOS, 0, (LPARAM)&pos);
    if (covered()) {
        reserve = true;
        layout();
        SendMessage(edit, EM_SCROLLCARET, 0, 0);
        if (center)
            reveal(true);
    }
}
#include "note_menu.hpp"
void runNoteAction(S name, int command) {
    switch (command) {
    case 1:
        beginName(name);
        break;
    case 2: {
        auto copy = db.unique(fs::path(name).stem().wstring() + L" - 副本");
        if (name == db.current)
            writeFile(db.dir / copy, lines(document()), false);
        else
            fs::copy_file(db.dir / name, db.dir / copy);
        refresh();
        break;
    }
    case 3:
        ShellExecute(win, L"open", L"explorer.exe",
                     (L"/select,\"" + (db.dir / name).wstring() + L"\"").c_str(), nullptr, SW_NORMAL);
        break;
    case 4: {
        if (MessageBox(win, (L"将「" + name + L"」移到回收站？").c_str(), L"QuickNote",
                       MB_YESNO | MB_DEFBUTTON2 | MB_ICONWARNING) != IDYES)
            return;
        if (!save())
            return;
        S path = (db.dir / name).wstring();
        path += L'\0';
        SHFILEOPSTRUCT op{};
        op.hwnd = win;
        op.wFunc = FO_DELETE;
        op.pFrom = path.c_str();
        op.fFlags = FOF_ALLOWUNDO | FOF_NOERRORUI | FOF_SILENT;
        if (SHFileOperation(&op) || op.fAnyOperationsAborted || fs::exists(db.dir / name))
            return;
        db.forget(name);
        if (name == db.current) {
            auto notes = db.list();
            if (notes.empty()) {
                auto n = db.unique(L"未命名");
                writeFile(db.dir / n, L"", false);
                notes.push_back(n);
            }
            if (!load(notes.front())) {
                db.current = db.unique(L"未命名");
                writeFile(db.dir / db.current, L"", false);
                load(db.current);
            }
            setDrawer(true);
        }
        refresh();
        saveConfig();
        break;
    }
    }
}
void updateHot(int i, Key k) {
    int next = hotId[i] == i * 2 + 1 ? i * 2 + 2 : i * 2 + 1;
    if (hot[i] && db.keys[i] == k)
        return;
    if (RegisterHotKey(win, next, k.mod | MOD_NOREPEAT, k.vk)) {
        if (hot[i])
            UnregisterHotKey(win, hotId[i]);
        db.keys[i] = k;
        hotId[i] = next;
        hot[i] = true;
    } else if (settings)
        warn(L"组合键被占用，已保留原快捷键。");
}
void syncOverlay();
void applyWindow() {
    DWORD ex = GetWindowLong(win, GWL_EXSTYLE);
    DWORD flags = WS_EX_TRANSPARENT | WS_EX_NOACTIVATE;
    SetWindowLong(win, GWL_EXSTYLE, pass ? ex | flags : ex & ~flags);
    SetWindowPos(win, db.pin || pass ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0,
                 SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE);
    SendMessage(edit, EM_SETREADONLY, pass, 0);
    if (finder.visible)
        invalidate(edit);
    syncFieldHint();
    SetLayeredWindowAttributes(win, 0, BYTE(max(1, (alpha() * 255 + 50) / 100)), LWA_ALPHA);
    layout();
    syncOverlay();
}
void togglePin() {
    db.pin = !db.pin;
    applyWindow();
    saveConfig();
}
POINT hiddenScroll{};
bool restoreScroll = false;
void showNote() {
    if (settings) {
        SetForegroundWindow(settings);
        return;
    }
    if (pass) {
        pass = false;
        applyWindow();
    }
    ShowWindow(win, deferredMax ? SW_MAXIMIZE : IsIconic(win) ? SW_RESTORE : SW_SHOW);
    deferredMax = false;
    SetForegroundWindow(win);
    setDrawer(false);
    SetFocus(edit);
    if (restoreScroll) {
        restoreScroll = false;
        restoreViewport(hiddenScroll);
        paint();
    }
}
void geometry();
void hideNote() {
    if (!save())
        return;
    if (IsWindowVisible(win) && !IsIconic(win)) {
        hiddenScroll = viewportPosition();
        restoreScroll = true;
    }
    geometry();
    pass = false;
    setDrawer(false);
    ShowWindow(win, SW_HIDE);
    applyWindow();
    saveConfig();
}
void togglePass() {
    if (settings) {
        SetForegroundWindow(settings);
        return;
    }
    if (pass) {
        showNote();
        return;
    }
    if (!save())
        return;
    setDrawer(false);
    pass = true;
    applyWindow();
    if (GetForegroundWindow() == win) {
        HWND next = GetWindow(win, GW_HWNDNEXT);
        while (next && (!IsWindowVisible(next) || !IsWindowEnabled(next) || IsIconic(next) ||
                        GetWindow(next, GW_OWNER) == win ||
                        (GetWindowLong(next, GWL_EXSTYLE) & (WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE))))
            next = GetWindow(next, GW_HWNDNEXT);
        if (next)
            SetForegroundWindow(next);
    }
    if (IsIconic(win))
        ShowWindow(win, SW_RESTORE);
    ShowWindow(win, deferredMax ? SW_MAXIMIZE : SW_SHOWNOACTIVATE);
    deferredMax = false;
    syncOverlay();
}
void mini() {
    if (!IsWindowVisible(win) || IsIconic(win))
        showNote();
    setDrawer(false);
    db.mini = !db.mini;
    layout();
    SetTimer(win, Prefs, 80, nullptr);
}

#include "settings.hpp"

#include "tray_menu.hpp"
#include "ink.hpp"
bool inkReady = false;
void syncOverlay() {
    editorCaret.request();
    mainEdges.update(win);
    if (!overlay)
        return;
    if (alpha() == 100 || !IsWindowVisible(win) || IsIconic(win)) {
        ShowWindow(overlay, SW_HIDE);
        return;
    }
    RECT r;
    GetWindowRect(win, &r);
    SetWindowPos(overlay, nullptr, r.left, r.top, 0, 0, SWP_NOACTIVATE | SWP_NOZORDER | SWP_NOSIZE);
    if (!IsWindowVisible(overlay)) {
        invalidate(win);
        UpdateWindow(win);
    }
}
void render(HWND h, HDC target) {
    RECT r;
    GetClientRect(h, &r);
    if (!r.right || !r.bottom)
        return;
    bool transparent = h == win && alpha() < 100 && IsWindowVisible(win) && !IsIconic(win);
    HDC dc = CreateCompatibleDC(target);
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = r.right;
    info.bmiHeader.biHeight = -r.bottom;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    void *bits = nullptr;
    auto bmp = transparent ? CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0)
                           : CreateCompatibleBitmap(target, r.right, r.bottom);
    if (!bmp) {
        DeleteDC(dc);
        return;
    }
    auto prev = SelectObject(dc, bmp);
    if (h == trayPopup.handle)
        trayPopup.draw(dc);
    else if (h == notePopup.handle)
        notePopup.draw(dc);
    else if (h == settings)
        drawSettings(dc);
    else
        drawMain(dc);
    BitBlt(target, 0, 0, r.right, r.bottom, dc, 0, 0, SRCCOPY);
    if (h == win && finder.visible)
        invalidate(finder.surface);
    if (transparent) {
        inkReady = presentInk(dc, static_cast<DWORD *>(bits), r.right, r.bottom);
        if (!inkReady)
            ShowWindow(overlay, SW_HIDE);
        else if (!IsWindowVisible(overlay))
            ShowWindow(overlay, SW_SHOWNOACTIVATE);
    }
    SelectObject(dc, prev);
    DeleteObject(bmp);
    DeleteDC(dc);
}
void geometry() {
    if (!ready)
        return;
    WINDOWPLACEMENT wp{};
    wp.length = sizeof(wp);
    GetWindowPlacement(win, &wp);
    RECT r = wp.rcNormalPosition;
    if (!IsIconic(win) && !IsZoomed(win))
        GetWindowRect(win, &r);
    else {
        MONITORINFO info{};
        info.cbSize = sizeof(info);
        GetMonitorInfo(MonitorFromWindow(win, MONITOR_DEFAULTTONEAREST), &info);
        OffsetRect(&r, info.rcWork.left - info.rcMonitor.left, info.rcWork.top - info.rcMonitor.top);
    }
    bool full = deferredMax || IsZoomed(win) || (IsIconic(win) && (wp.flags & WPF_RESTORETOMAXIMIZED));
    wostringstream encoded;
    encoded.precision(12);
    encoded << r.left * 96.0 / dpi << L"," << r.top * 96.0 / dpi << L"," << (r.right - r.left) * 96.0 / dpi
            << L"," << (r.bottom - r.top) * 96.0 / dpi << (full ? L"|1" : L"|0") << (db.mini ? L"|1" : L"|0");
    db.geometry = encoded.str();
}
RECT fit(RECT r) {
    MONITORINFO info{};
    info.cbSize = sizeof(info);
    GetMonitorInfo(MonitorFromRect(&r, MONITOR_DEFAULTTONEAREST), &info);
    auto a = info.rcWork;
    int w = min(r.right - r.left, a.right - a.left), h = min(r.bottom - r.top, a.bottom - a.top);
    int x = clamp(r.left, a.left, a.right - w), y = clamp(r.top, a.top, a.bottom - h);
    return {x, y, x + w, y + h};
}
RECT initial(bool &full) {
    RECT a;
    SystemParametersInfo(SPI_GETWORKAREA, 0, &a, 0);
    int w = px(650), h = px(455), x = (a.right + a.left - w) / 2, y = (a.bottom + a.top - h) / 2;
    double sx, sy, sw, sh;
    int mx, miniFlag;
    if (db.remember &&
        swscanf(db.geometry.c_str(), L"%lf,%lf,%lf,%lf|%d|%d", &sx, &sy, &sw, &sh, &mx, &miniFlag) == 6 &&
        abs(sx) < 100000 && abs(sy) < 100000 && sw >= 259 && sh >= 139 && sw < 50000 && sh < 50000) {
        x = lround(sx * dpi / 96.0);
        y = lround(sy * dpi / 96.0);
        w = max(px(260), int(lround(sw * dpi / 96.0)));
        h = max(px(140), int(lround(sh * dpi / 96.0)));
        full = mx == 1;
        db.mini = miniFlag == 1;
    }
    return fit({x, y, x + w, y + h});
}
void openSettings() {
    notePopup.close();
    if (settings) {
        SetForegroundWindow(settings);
        return;
    }
    if (pass || !IsWindowVisible(win) || IsIconic(win))
        showNote();
    setDrawer(false);
    checkStartup();
    RECT r;
    GetWindowRect(win, &r);
    int x = (r.left + r.right - px(510)) / 2, y = (r.top + r.bottom - px(375)) / 2;
    RECT p = fit({x, y, x + px(510), y + px(375)});
    settings = CreateWindowEx(WS_EX_TOOLWINDOW, L"QNSettings", L"QuickNote 设置", WS_POPUP, p.left, p.top,
                              px(510), px(375), win, nullptr, app, nullptr);
    if (!settings) {
        warn(L"设置窗口创建失败");
        return;
    }
    shapeWindow(settings);
    hover = -1;
    EnableWindow(win, FALSE);
    paint();
    ShowWindow(settings, SW_SHOW);
    settingsEdges.update(settings);
    SetForegroundWindow(settings);
}
void quit() {
    trayPopup.close();
    notePopup.close();
    if (settings)
        dismiss();
    if (!save()) {
        showNote();
        return;
    }
    geometry();
    saveConfig();
    ready = false;
    if (tray.cbSize) {
        Shell_NotifyIcon(NIM_DELETE, &tray);
        tray.cbSize = 0;
    }
    DestroyWindow(win);
}
void invoke(int id, POINT p, bool context = false) {
    if (id >= 1000) {
        int i = (id - 1000) / 2;
        if (!drawer || p.y >= px(bottom()) || i >= int(found.size()))
            return;
        if (context || id % 2) {
            ClientToScreen(win, &p);
            notePopup.open(found[i], p);
        } else
            load(found[i]);
        return;
    }
    if (context)
        return;
    if (id >= FindBar::Case && id <= FindBar::All) {
        finder.invoke(id);
        return;
    }
    switch (id) {
    case 0:
        setDrawer(!drawer);
        break;
    case 1:
        togglePass();
        break;
    case 2:
        togglePin();
        break;
    case 3:
        openSettings();
        break;
    case 4:
        ShowWindow(win, SW_MINIMIZE);
        break;
    case 5:
        ShowWindow(win, IsZoomed(win) ? SW_RESTORE : SW_MAXIMIZE);
        break;
    case 6:
        hideNote();
        break;
    case 7:
        mini();
        break;
    case 10:
        beginName();
        break;
    case 12:
        confirm();
        break;
    case 13:
        cancelName();
        break;
    }
}
void trayMenu() {
    POINT p;
    GetCursorPos(&p);
    trayPopup.open(p);
}
void seekList(int y) {
    int count = int(found.size()) - pageRows();
    if (count <= 0)
        return;
    int span = max(1, bottom() - listY());
    int thumb = max(8, span * pageRows() / int(found.size()));
    first = clamp(MulDiv(y - listY() - thumb / 2, count, max(1, span - thumb)), 0, count);
    paint();
}
void scrollList(int delta) {
    if (editingName)
        return;
    first = clamp(first + delta, 0, max(0, int(found.size()) - pageRows()));
    paint();
}
void onTimer(UINT id) {
    if (id != Animate)
        KillTimer(win, id);
    switch (id) {
    case Autosave:
        save();
        break;
    case Prefs:
        geometry();
        saveConfig();
        break;
    case Search:
        if (drawer && !editingName)
            refresh();
        break;
    case Animate: {
        int diff = (drawer ? drawerWidth() : 0) - slide;
        if (abs(diff) < 3) {
            slide += diff;
            KillTimer(win, Animate);
        } else
            slide += int(ceil(abs(diff) * 0.34)) * (diff > 0 ? 1 : -1);
        layout();
        break;
    }
    }
}
int modifier() {
    return (GetKeyState(VK_CONTROL) < 0 ? 2 : 0) | (GetKeyState(VK_MENU) < 0 ? 1 : 0) |
           (GetKeyState(VK_SHIFT) < 0 ? 4 : 0) |
           (GetKeyState(VK_LWIN) < 0 || GetKeyState(VK_RWIN) < 0 ? 8 : 0);
}
bool keyDown(int k, bool repeat, int modifiers = modifier()) {
    if (trayPopup.handle)
        return trayPopup.key(k);
    if (notePopup.handle) {
        if (!notePopup.recent.empty() && Key{modifiers, k} == db.keys[2]) {
            if (!repeat)
                notePopup.close();
            return true;
        }
        return notePopup.key(k);
    }
    Key key{modifiers, k};
    if (settings) {
        if (appearanceList.id && appearanceList.key(k))
            return true;
        if (record >= 0) {
            recordKey(key);
            return true;
        }
        if (k == VK_ESCAPE) {
            if (dragAction >= 0) {
                dragAction = -1;
                ReleaseCapture();
                invalidate(settings);
            } else
                dismiss();
            return true;
        }
        if (settingPage == LayoutPrefs && k == VK_TAB) {
            focusAction = (focusAction + (key.mod & 4 ? -1 : 1) + actionCount) % actionCount;
            invalidate(settings);
            return true;
        }
        if (settingPage == LayoutPrefs && focusAction >= 0 && k >= VK_LEFT && k <= VK_DOWN) {
            for (int j = 0; j < 3; j++) {
                auto &g = db.group[j];
                auto it = find(g.begin(), g.end(), actions[focusAction]);
                if (it == g.end())
                    continue;
                int target = clamp(j + (k == VK_UP ? -1 : k == VK_DOWN ? 1 : 0), 0, 2);
                int slot = target != j ? int(db.group[target].size())
                                       : int(it - g.begin()) + (k == VK_LEFT    ? -1
                                                                : k == VK_RIGHT ? 2
                                                                                : 0);
                moveAction(focusAction, target, slot);
                break;
            }
            return true;
        }
        if (k == VK_TAB) {
            settingPage = (settingPage + (key.mod & 4 ? TabCount - 1 : 1)) % TabCount;
            invalidate(settings);
            return true;
        }
        return false;
    }
    if (pass)
        return true;
    if (key.mod == 2 && (k == 'F' || k == 'H')) {
        if (!repeat) {
            if (drawer) {
                if (editingName)
                    return true;
                setDrawer(false);
            }
            column.clear();
            finder.open(k == 'H');
        }
        return true;
    }
    if (finder.visible) {
        if (finder.input() && key.mod == 2 && k == 'A') {
            SendMessage(GetFocus(), EM_SETSEL, 0, -1);
            return true;
        }
        if (k == VK_ESCAPE) {
            finder.close();
            return true;
        }
        if (k == VK_F3 && (key.mod == 0 || key.mod == 4)) {
            finder.invoke(key.mod ? FindBar::Previous : FindBar::Next);
            return true;
        }
        if (finder.input() && (key.mod == 0 || key.mod == 4) && !editorCaret.composing) {
            if (!key.mod && (k == VK_UP || k == VK_DOWN)) {
                finder.invoke(k == VK_UP ? FindBar::Previous : FindBar::Next);
                return true;
            }
            if (k == VK_RETURN) {
                finder.invoke(GetFocus() == replaceInput ? FindBar::Replace
                              : key.mod                  ? FindBar::Previous
                                                         : FindBar::Next);
                return true;
            }
            if (k == VK_TAB) {
                if (!finder.expanded)
                    finder.invoke(FindBar::Expand);
                else
                    SetFocus(GetFocus() == findInput ? replaceInput : findInput);
                return true;
            }
        }
    }
    if (GetFocus() == edit) {
        if (column.active()) {
            if (k == VK_ESCAPE) {
                column.clear();
                return true;
            }
            if (key.mod == 2 && (k == 'C' || k == 'X' || k == 'V')) {
                SendMessage(edit, k == 'C' ? WM_COPY : k == 'X' ? WM_CUT : WM_PASTE, 0, 0);
                return true;
            }
            if (k == VK_DELETE || k == VK_BACK) {
                column.replace(L"");
                return true;
            }
            if (k == VK_TAB && !key.mod) {
                column.replace(L"\t");
                return true;
            }
            if (k != VK_MENU && k != VK_CONTROL && k != VK_SHIFT &&
                (key.mod & 2 || k == VK_RETURN || k == VK_TAB || (k >= VK_PRIOR && k <= VK_DOWN)))
                column.clear();
        }
        if (k == VK_TAB && (key.mod == 0 || key.mod == 4)) {
            indentLines(key.mod == 4);
            return true;
        }
    }
    if (key == db.keys[2]) {
        if (!repeat)
            notePopup.openRecent();
        return true;
    }
    if (key.mod == 2) {
        if (k == 'N') {
            if (!repeat)
                beginName();
            return true;
        }
        if (k == 'S') {
            save();
            return true;
        }
        if (k == VK_TAB) {
            if (cycle.empty())
                cycle = db.list();
            if (!cycle.empty()) {
                auto it = find(cycle.begin(), cycle.end(), db.current);
                load(it == cycle.end() || ++it == cycle.end() ? cycle.front() : *it);
            }
            return true;
        }
    }
    if (k == VK_ESCAPE) {
        if (editingName)
            cancelName();
        else if (drawer)
            setDrawer(false);
        else
            hideNote();
        return true;
    }
    if (k == VK_F2) {
        beginName(db.current);
        return true;
    }
    if (drawer && GetFocus() == field) {
        if (k == VK_RETURN) {
            if (!editingName && KillTimer(win, Search))
                refresh();
            if (editingName)
                confirm();
            else if (!found.empty())
                load(found[selected]);
            return true;
        }
        if (!editingName && !found.empty() && (k == VK_UP || k == VK_DOWN)) {
            selected = clamp(selected + (k == VK_UP ? -1 : 1), 0, int(found.size()) - 1);
            first = clamp(first, max(0, selected - pageRows() + 1), selected);
            paint();
            return true;
        }
    }
    return false;
}
int wheel = 0;
LRESULT CALLBACK editProc(HWND h, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR) {
    // Ignore the entire gesture before RichEdit can move the caret or change the selection.
    if (msg == WM_RBUTTONDOWN || msg == WM_RBUTTONUP || msg == WM_RBUTTONDBLCLK || msg == WM_CONTEXTMENU)
        return 0;
    if (ready && msg == WM_VSCROLL && verticalCommand(LOWORD(wp)))
        return 0;
    if (msg == WM_IME_STARTCOMPOSITION) {
        CHARRANGE selection{};
        SendMessage(h, EM_EXGETSEL, 0, (LPARAM)&selection);
        compositionStart = selection.cpMin;
    }
    if (msg == WM_SETCURSOR && LOWORD(lp) == HTCLIENT) {
        SetCursor(textPointer.get());
        return TRUE;
    }
    if (msg == WM_LBUTTONDOWN && drawer && leftEdge() == 0) {
        setDrawer(false);
        return 0;
    }
    if (msg == WM_LBUTTONDOWN && modifier() == 1 && !pass) {
        column.begin({GET_X_LPARAM(lp), GET_Y_LPARAM(lp)});
        return 0;
    }
    if (column.dragging && (msg == WM_MOUSEMOVE || msg == WM_LBUTTONUP)) {
        column.moveTo({GET_X_LPARAM(lp), GET_Y_LPARAM(lp)});
        if (msg == WM_LBUTTONUP)
            column.finish();
        return 0;
    }
    if ((column.active() || finder.highlighting()) && alpha() == 100 && msg == WM_PAINT) {
        PAINTSTRUCT ps{};
        HDC dc = BeginPaint(h, &ps);
        DefSubclassProc(h, WM_PRINTCLIENT, (WPARAM)dc, PRF_CLIENT | PRF_ERASEBKGND);
        {
            Gdiplus::Graphics g(dc);
            drawMatches(g, {});
            if (column.active())
                column.draw(g, {});
        }
        EndPaint(h, &ps);
        return 0;
    }
    if (column.active()) {
        if (msg == WM_COPY || msg == WM_CUT) {
            if (column.copy() && msg == WM_CUT)
                column.replace(L"");
            return 0;
        }
        if (msg == WM_PASTE) {
            column.paste();
            return 0;
        }
        if (msg == WM_CLEAR) {
            column.replace(L"");
            return 0;
        }
        if (msg == WM_CHAR && IS_HIGH_SURROGATE(wp))
            column.clear();
        else if (msg == WM_CHAR && wp >= 32 && wp != 127) {
            column.replace(S(1, wchar_t(wp)));
            return 0;
        }
        if (msg == WM_LBUTTONDOWN || msg == WM_KILLFOCUS || msg == WM_SIZE || msg == WM_SETFONT ||
            msg == EM_SETSEL || msg == EM_EXSETSEL || msg == EM_SETTEXTEX || msg == WM_UNDO ||
            msg == EM_REDO || msg == WM_IME_STARTCOMPOSITION || (msg == WM_CAPTURECHANGED && column.dragging))
            column.clear();
    }
    if (msg == WM_MOUSEWHEEL && drawer) {
        POINT pointerPos{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        ScreenToClient(win, &pointerPos);
        if (pointerPos.x < px(slide)) {
            scrollList(GET_WHEEL_DELTA_WPARAM(wp) > 0 ? -3 : 3);
            return 0;
        }
    }
    if (msg == WM_MOUSEWHEEL) {
        int delta = GET_WHEEL_DELTA_WPARAM(wp);
        if ((GET_KEYSTATE_WPARAM(wp) & (MK_CONTROL | MK_SHIFT)) == MK_CONTROL) {
            wheel += delta;
            int change = wheel / 120;
            wheel %= 120;
            if (change) {
                db.opacity = clamp(db.opacity + 5 * change, 0, 100);
                applyWindow();
                SetTimer(win, Prefs, 400, nullptr);
            }
            return 0;
        }
        if ((GET_KEYSTATE_WPARAM(wp) & (MK_CONTROL | MK_SHIFT)) == MK_SHIFT && !db.wrap) {
            POINT p = viewportPosition();
            p.x = max(0L, p.x - delta * px(db.size) / 30);
            SendMessage(h, EM_SETSCROLLPOS, 0, (LPARAM)&p);
            paint();
            return 0;
        }
        if (!(GET_KEYSTATE_WPARAM(wp) & (MK_CONTROL | MK_SHIFT))) {
            scrollWheel(delta);
            return 0;
        }
    }
    auto result = DefSubclassProc(h, msg, wp, lp);
    if (msg == WM_MOUSEMOVE && !pass && !(wp & MK_LBUTTON))
        SetCursor(textPointer.get());
    if (msg == WM_IME_ENDCOMPOSITION || msg == WM_KILLFOCUS)
        compositionStart = -1;
    if (msg == WM_IME_COMPOSITION || msg == WM_IME_ENDCOMPOSITION)
        paint();
    if (msg == WM_SIZE && ready && h == edit) {
        clipEditor();
        paint();
    }
    if (msg == WM_VSCROLL || msg == WM_MOUSEWHEEL || msg == WM_HSCROLL || msg == WM_KEYUP)
        paint();
    return result;
}
LRESULT CALLBACK windowProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    try {
        bool prefs = h == settings;
        POINT p{GET_X_LPARAM(l), GET_Y_LPARAM(l)};
        // WS_THICKFRAME is retained for resizing. Windows must not paint
        // its traditional activation frame on top of our client area.
        if (h == win && m == WM_NCPAINT)
            return 0;
        if (h == win && m == WM_NCACTIVATE && !IsIconic(h))
            return DefWindowProc(h, m, w, -1);
        if (h == win && notePopup.handle && notePopup.route(m, w, p))
            return 0;
        if (m == WM_ERASEBKGND)
            return 1;
        if (m == WM_SETCURSOR && LOWORD(l) == HTCLIENT) {
            POINT now;
            GetCursorPos(&now);
            ScreenToClient(h, &now);
            int id = h == trayPopup.handle ? trayPopup.hit(now) : findHit(prefs ? options : hits, now);
            if (prefs && appearanceList.id && appearanceList.rowAt(now) >= 0)
                id = 9;
            if (id >= 0) {
                SetCursor(LoadCursor(nullptr, prefs && id >= 100 ? IDC_SIZEALL : IDC_HAND));
                return TRUE;
            }
        }
        if (m == WM_NCCALCSIZE && (GetWindowLong(h, GWL_STYLE) & WS_THICKFRAME))
            return 0;
        if (m == WM_PAINT) {
            PAINTSTRUCT ps;
            auto dc = BeginPaint(h, &ps);
            if (ready && h != overlay)
                render(h, dc);
            EndPaint(h, &ps);
            if (h == win)
                editorCaret.request();
            return 0;
        }
        if (h == trayPopup.handle)
            return trayPopup.message(m, w, l, p);
        if (h == overlay || h == notePopup.handle)
            return DefWindowProc(h, m, w, l);
        if (!ready)
            return DefWindowProc(h, m, w, l);
        if (prefs) {
            int hit = findHit(options, p);
            switch (m) {
            case WM_MOVE:
                settingsEdges.update(h);
                break;
            case WM_ACTIVATE:
                if (!LOWORD(w))
                    appearanceList.close();
                if (LOWORD(w)) {
                    checkStartup();
                    invalidate(h);
                }
                break;
            case WM_CLOSE:
                dismiss();
                return 0;
            case WM_MOUSEWHEEL:
                if (appearanceList.id)
                    appearanceList.scroll(GET_WHEEL_DELTA_WPARAM(w) > 0 ? -1 : 1);
                return 0;
            case WM_LBUTTONDOWN:
                if (appearanceList.id && appearanceList.click(p))
                    return 0;
                if (hit >= 100) {
                    startLayoutDrag(hit, p);
                    SetCapture(h);
                    dropTarget(p);
                } else if (hit == 12 || hit == 13 || hit == 14) {
                    sliding = hit;
                    SetCapture(h);
                    slideValue(hit, dip(p.x));
                } else if (hit >= 0)
                    settingAction(hit);
                else if (p.y < px(38))
                    SendMessage(h, WM_NCLBUTTONDOWN, HTCAPTION, GetMessagePos());
                return 0;
            case WM_MOUSEMOVE:
                if (appearanceList.id)
                    appearanceList.cursor = appearanceList.rowAt(p);
                if (sliding >= 0)
                    slideValue(sliding, dip(p.x));
                if (dragAction >= 0)
                    dropTarget(p);
                invalidate(h);
                return 0;
            case WM_LBUTTONUP:
                if (dragAction >= 0) {
                    dropTarget(p);
                    if (dragSide >= 0)
                        moveAction(dragAction, dragSide, dragAt);
                }
                if (GetCapture() == h)
                    ReleaseCapture();
                return 0;
            case WM_CAPTURECHANGED:
                sliding = dragAction = -1;
                invalidate(h);
                return 0;
            }
            return DefWindowProc(h, m, w, l);
        }
        if (h != win)
            return DefWindowProc(h, m, w, l);
        if (m == taskbar) {
            Shell_NotifyIcon(NIM_ADD, &tray);
            return 0;
        }
        switch (m) {
        case WM_NCCALCSIZE:
            return 0;
        case WM_NCHITTEST: {
            ScreenToClient(h, &p);
            if (!IsZoomed(h)) {
                RECT bounds{};
                GetClientRect(h, &bounds);
                const int edge = px(5), corner = px(9);
                const LONG right = bounds.right - 1 - p.x, bottom = bounds.bottom - 1 - p.y;
                // Rounded corners clip the outermost pixels of the resize target.
                if (min(p.x, right) < corner && min(p.y, bottom) < corner) {
                    if (p.y < corner)
                        return p.x < corner ? HTTOPLEFT : HTTOPRIGHT;
                    return p.x < corner ? HTBOTTOMLEFT : HTBOTTOMRIGHT;
                }
                if (min(p.y, bottom) < edge)
                    return p.y < edge ? HTTOP : HTBOTTOM;
                if (min(p.x, right) < edge)
                    return p.x < edge ? HTLEFT : HTRIGHT;
            }
            if (dip(p.y) < top() && findHit(hits, p) < 0)
                return HTCAPTION;
            return HTCLIENT;
        }
        case WM_GETMINMAXINFO: {
            auto mm = (MINMAXINFO *)l;
            mm->ptMinTrackSize = {px(260), px(140)};
            MONITORINFO mi{};
            mi.cbSize = sizeof(mi);
            GetMonitorInfo(MonitorFromWindow(win, MONITOR_DEFAULTTONEAREST), &mi);
            auto a = mi.rcWork;
            mm->ptMaxPosition = {a.left - mi.rcMonitor.left, a.top - mi.rcMonitor.top};
            mm->ptMaxSize = {a.right - a.left, a.bottom - a.top};
            return 0;
        }
        case WM_SIZE:
        case WM_MOVE:
            if (!IsIconic(h) && m == WM_SIZE) {
                shapeWindow(h);
                layout(true);
                finder.reveal();
            }
            syncOverlay();
            SetTimer(win, Prefs, 450, nullptr);
            break;
        case WM_SHOWWINDOW:
            if (!w)
                mainEdges.hide();
            PostMessage(h, refreshMsg, 0, 0);
            break;
        case WM_SETTINGCHANGE:
            if (db.theme == 2) {
                chooseTheme(db.theme);
                applyWindow();
                invalidate(settings);
            }
            break;
        case WM_TIMER:
            if (w == CaretBlink)
                editorCaret.update(true);
            else
                onTimer(UINT(w));
            return 0;
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORSTATIC:
            SetBkColor((HDC)w, bg);
            SetTextColor((HDC)w, ink);
            return (LRESULT)paper;
        case WM_COMMAND:
            if ((HWND)l == edit && HIWORD(w) == EN_CHANGE && !loading) {
                column.clear();
                dirty = true;
                status = L"待保存";
                int g = gutter();
                auto data = stats();
                if (finder.visible && !finder.busy) {
                    finder.scan(move(data));
                    finder.syncSelection();
                }
                if (g != gutter() || db.mini)
                    layout();
                if (db.autosave)
                    SetTimer(h, Autosave, 450, nullptr);
            } else if (finder.visible && ((HWND)l == findInput || (HWND)l == replaceInput)) {
                if ((HWND)l == findInput && HIWORD(w) == EN_CHANGE)
                    finder.changed();
                if (HIWORD(w) == EN_CHANGE || HIWORD(w) == EN_SETFOCUS || HIWORD(w) == EN_KILLFOCUS)
                    paint();
            } else if ((HWND)l == field && HIWORD(w) == EN_CHANGE && drawer) {
                if (!editingName) {
                    query = text(field);
                    SetTimer(h, Search, 90, nullptr);
                }
                paint();
            } else if ((HWND)l == edit && HIWORD(w) == EN_VSCROLL)
                paint();
            return 0;
        case WM_NOTIFY:
            if (((NMHDR *)l)->hwndFrom == edit && ((NMHDR *)l)->code == EN_SELCHANGE) {
                finder.syncSelection();
                auto cr = ((SELCHANGE *)l)->chrg;
                caret = max(0L, cr.cpMax);
                selectedWords = 0;
                if (!finder.busy && cr.cpMax > cr.cpMin) {
                    S s(size_t(cr.cpMax - cr.cpMin) * 2 + 2, 0);
                    int len = SendMessage(edit, EM_GETSELTEXT, 0, (LPARAM)s.data());
                    if (len > 0) {
                        s.resize(len);
                        selectedWords = countWords(s);
                    }
                }
                paint();
            }
            return 0;
        case WM_CAPTURECHANGED:
            scrolling = -1;
            paint();
            return 0;
        case WM_LBUTTONUP:
            if (GetCapture() == h)
                ReleaseCapture();
            return 0;
        case WM_MOUSEMOVE: {
            if (scrolling >= 0 && GetCapture() == h) {
                dragTrack(p);
                return 0;
            }
            if (GetCapture() == h && drawer && (w & MK_LBUTTON)) {
                seekList(dip(p.y));
                return 0;
            }
            listPointer = p;
            int id = findHit(hits, p);
            if (id != clickedTitle)
                clickedTitle = -1;
            if (id != hover) {
                hover = id;
                setTip(h, id);
                paint();
            }
            TRACKMOUSEEVENT tr{sizeof(tr), TME_LEAVE, h, 0};
            TrackMouseEvent(&tr);
            return 0;
        }
        case WM_MOUSELEAVE:
            listPointer = {-1, -1};
            clickedTitle = -1;
            hover = -1;
            paint();
            return 0;
        case WM_LBUTTONDOWN: {
            RECT findArea = finder.bounds();
            if (!PtInRect(&findArea, p) && beginTrack(p))
                return 0;
            if (drawer && !editingName && int(found.size()) > pageRows() && dip(p.y) >= listY() &&
                dip(p.x) >= slide - 9 && dip(p.x) < slide) {
                SetCapture(h);
                seekList(dip(p.y));
                return 0;
            }
            int hit = findHit(hits, p);
            if (hit >= 0 && hit < actionCount) {
                clickedTitle = hit;
                paint();
            }
            if (hit >= 0) {
                // A fast click may arrive before the hover repaint adds the ellipsis hit.
                bool more = hit >= 1000 && p.x >= px(slide - 43) && p.x < px(slide - 12);
                invoke(hit, p, more);
            } else if (PtInRect(&findArea, p))
                return 0;
            else if (drawer && p.x > px(slide))
                setDrawer(false);
            else
                SetFocus(edit);
            return 0;
        }
        case WM_RBUTTONDOWN:
            invoke(findHit(hits, p), p, true);
            return 0;
        case WM_MOUSEWHEEL:
            ScreenToClient(h, &p);
            if (drawer && p.x < px(slide))
                scrollList(GET_WHEEL_DELTA_WPARAM(w) > 0 ? -3 : 3);
            else {
                static bool forwarding = false;
                if (!forwarding) {
                    forwarding = true;
                    SendMessage(edit, WM_MOUSEWHEEL, w, l);
                    forwarding = false;
                }
            }
            return 0;
        case WM_SETFOCUS:
            if (!pass)
                SetFocus(drawer ? field : edit);
            return 0;
        case WM_ACTIVATE:
            if (!LOWORD(w))
                cycle.clear();
            break;
        case WM_HOTKEY:
            trayPopup.close();
            if (settings) {
                SetForegroundWindow(settings);
                if (record >= 0)
                    for (int i = 0; i < 2; i++)
                        if (hotId[i] == int(w))
                            recordKey(db.keys[i]);
                return 0;
            }
            if (int(w) == hotId[1])
                togglePass();
            else if (int(w) == hotId[0]) {
                if (!pass && IsWindowVisible(win) && GetForegroundWindow() == win && !IsIconic(win))
                    hideNote();
                else
                    showNote();
            }
            return 0;
        case trayMsg:
            if (l == WM_LBUTTONUP) {
                trayPopup.close();
                showNote();
            }
            if (l == WM_RBUTTONUP)
                trayMenu();
            return 0;
        case caretMsg:
            editorCaret.pending = false;
            editorCaret.update();
            return 0;
        case refreshMsg:
            syncOverlay();
            return 0;
        case WM_QUERYENDSESSION:
            geometry();
            saveConfig();
            return save();
        case WM_CLOSE:
            notePopup.close();
            hideNote();
            return 0;
        case WM_DESTROY:
            break;
        }
        return DefWindowProc(h, m, w, l);
    } catch (...) {
        warn(L"操作失败，请检查工作目录和文件权限。");
        return 0;
    }
}

void cleanup() {
    if (tray.cbSize)
        Shell_NotifyIcon(NIM_DELETE, &tray);
    for (auto f : {ui, smallFont, boldFont, titleFont, icons, body, numberFont, trayFont, trayKeyFont})
        DeleteObject(f);
    DeleteObject(soft);
    DeleteObject(paper);
}
void launch(bool hidden, bool full, RECT r) {
    icon = LoadIcon(app, MAKEINTRESOURCE(1));
    taskbar = RegisterWindowMessage(L"TaskbarCreated");
    INITCOMMONCONTROLSEX cc{sizeof(cc), ICC_STANDARD_CLASSES | ICC_WIN95_CLASSES};
    InitCommonControlsEx(&cc);
    if (!LoadLibraryExW(L"Msftedit.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32))
        throw runtime_error("richedit");
    for (auto name : {L"QNMain", L"QNSettings", L"QNInk", L"QNNoteMenu", L"QNTrayMenu"}) {
        WNDCLASS wc{};
        wc.hInstance = app;
        wc.lpszClassName = name;
        wc.lpfnWndProc = windowProc;
        wc.hIcon = icon;
        wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
        RegisterClass(&wc);
    }
    ui = font(L"Microsoft YaHei UI", 14);
    smallFont = font(L"Microsoft YaHei UI", 12);
    trayFont = font(L"Microsoft YaHei UI", 11);
    trayKeyFont = font(L"Segoe UI", 10);
    titleFont = font(L"Microsoft YaHei", 15);
    boldFont = font(L"Microsoft YaHei UI", 14, 600);
    icons = font(L"Segoe MDL2 Assets", 14);
    palette();
    initFonts();
    win = CreateWindowEx(WS_EX_LAYERED | WS_EX_APPWINDOW, L"QNMain", L"QuickNote",
                         WS_POPUP | WS_THICKFRAME | WS_SYSMENU | WS_MINIMIZEBOX | WS_MAXIMIZEBOX |
                             WS_CLIPCHILDREN,
                         r.left, r.top, r.right - r.left, r.bottom - r.top, nullptr, nullptr, app, nullptr);
    if (!win)
        throw runtime_error("window");
    tooltip = CreateWindowEx(WS_EX_TOPMOST, TOOLTIPS_CLASS, nullptr, WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX,
                             CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, win, nullptr, app,
                             nullptr);
    edit = CreateWindowEx(0, MSFTEDIT_CLASS, L"",
                          WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_VSCROLL | WS_HSCROLL |
                              ES_DISABLENOSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_AUTOHSCROLL |
                              ES_WANTRETURN | ES_NOHIDESEL,
                          0, 0, 1, 1, win, (HMENU)101, app, nullptr);
    field =
        CreateWindowEx(0, L"EDIT", L"", WS_CHILD | ES_AUTOHSCROLL, 0, 0, 1, 1, win, (HMENU)102, app, nullptr);
    finder.surface =
        CreateWindowEx(0, L"STATIC", L"", WS_CHILD | WS_CLIPSIBLINGS, 0, 0, 1, 1, win, nullptr, app, nullptr);
    if (!finder.surface || !SetWindowSubclass(finder.surface, FindBar::panelProc, 1, 0))
        throw runtime_error("find surface");
    auto makeInput = [](int id) {
        HWND h = CreateWindowEx(0, L"EDIT", L"", WS_CHILD | ES_AUTOHSCROLL, 0, 0, 1, 1, win,
                                (HMENU)(INT_PTR)id, app, nullptr);
        SendMessage(h, WM_SETFONT, (WPARAM)ui, TRUE);
        SendMessage(h, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(px(2), px(2)));
        return h;
    };
    findInput = makeInput(103);
    replaceInput = makeInput(104);
    SendMessage(findInput, EM_SETCUEBANNER, TRUE, (LPARAM)L"查找");
    SendMessage(replaceInput, EM_SETCUEBANNER, TRUE, (LPARAM)L"替换");
    if (!edit || !field || !findInput || !replaceInput)
        throw runtime_error("editor");
    SendMessage(edit, EM_SETTEXTMODE, TM_PLAINTEXT | TM_MULTILEVELUNDO | TM_MULTICODEPAGE, 0);
    SendMessage(edit, EM_EXLIMITTEXT, 0, 0x7ffffffe);
    SendMessage(edit, EM_SETEVENTMASK, 0, ENM_CHANGE | ENM_SELCHANGE | ENM_SCROLL);
    SetWindowSubclass(edit, editProc, 1, 0);
    for (auto child : {edit, field, findInput, replaceInput})
        SetWindowSubclass(child, caretProc, 2, 0);
    SendMessage(field, WM_SETFONT, (WPARAM)ui, TRUE);
    SendMessage(field, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(px(5), px(3)));
    overlay = CreateWindowEx(WS_EX_LAYERED | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW,
                             L"QNInk", L"", WS_POPUP, 0, 0, 1, 1, win, nullptr, app, nullptr);
    auto notes = db.list();
    S name = db.current;
    if (notes.empty()) {
        name = db.unique(L"未命名");
        writeFile(db.dir / name, {}, false);
    } else if (find(notes.begin(), notes.end(), name) == notes.end())
        name = notes[0];
    if (!load(name))
        throw runtime_error("load");
    applyFont();
    ready = true;
    shapeWindow(win);
    SetWindowPos(win, nullptr, 0, 0, 0, 0,
                 SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    applyWindow();
    checkStartup(true);
    if (!testing) {
        tray.cbSize = sizeof(tray);
        tray.hWnd = win;
        tray.uID = 1;
        tray.uFlags = NIF_MESSAGE | NIF_TIP | NIF_ICON;
        tray.hIcon = icon;
        tray.uCallbackMessage = trayMsg;
        lstrcpy(tray.szTip, L"QuickNote · Win32");
        if (!Shell_NotifyIcon(NIM_ADD, &tray))
            hidden = false;
        if (!diag)
            for (int i = 0; i < 2; i++)
                updateHot(i, db.keys[i]);
        if (!diag && (!hot[0] || !hot[1])) {
            tray.uFlags |= NIF_INFO;
            tray.dwInfoFlags = NIIF_WARNING;
            lstrcpy(tray.szInfoTitle, L"QuickNote");
            lstrcpy(tray.szInfo, L"快捷键冲突，请从托盘打开设置调整组合键。");
            Shell_NotifyIcon(NIM_MODIFY, &tray);
            tray.uFlags &= ~NIF_INFO;
        }
    }
    if (!hidden) {
        ShowWindow(win, full ? SW_MAXIMIZE : diag ? SW_SHOWNOACTIVATE : SW_SHOWNORMAL);
        if (!diag)
            SetFocus(edit);
    } else
        deferredMax = full;
    geometry();
    saveConfig();
    syncOverlay();
}
#include "selftest.hpp"

} // namespace qn
int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, LPWSTR args, int) {
    using namespace qn;
    app = instance;
    S arg = trim(args);
    testing = arg == L"--self-test";
    diag = testing || arg == L"--benchmark";
    SetProcessDPIAware();
    auto screenDC = GetDC(nullptr);
    dpi = GetDeviceCaps(screenDC, LOGPIXELSX);
    ReleaseDC(nullptr, screenDC);
    OleInitialize(nullptr);
    wchar_t path[32768];
    GetModuleFileName(nullptr, path, 32768);
    executable = path;
    S signal = L"Local\\QuickNote.CharStar.ExitForUpdate";
    if (arg == L"--exit-for-update") {
        auto e = OpenEvent(EVENT_MODIFY_STATE, FALSE, signal.c_str());
        if (!e)
            return 2;
        SetEvent(e);
        CloseHandle(e);
        return 0;
    }
    bool hidden = arg == L"--startup";
    auto mutex = CreateMutex(nullptr, TRUE, diag ? nullptr : L"Local\\QuickNote.CharStar");
    if (!diag && GetLastError() == ERROR_ALREADY_EXISTS) {
        if (!hidden)
            warn(L"QuickNote 已在运行，请点击托盘图标。");
        return 0;
    }
    auto stop = CreateEvent(nullptr, FALSE, FALSE, diag ? nullptr : signal.c_str());
    ULONG_PTR gdiplus = 0;
    Gdiplus::GdiplusStartupInput input;
    if (Gdiplus::GdiplusStartup(&gdiplus, &input, nullptr) != Gdiplus::Ok)
        return 1;
    int code = 0;
    try {
        auto dir = fs::path(path).parent_path() / L"Workspace";
        if (testing)
            dir = dir.parent_path() / (L"test-" + to_wstring(GetTickCount64())) / L"Workspace";
        if (arg == L"--benchmark")
            dir = dir.parent_path() / L"Benchmark";
        if (!diag && !fs::exists(dir)) {
            wchar_t local[MAX_PATH]{};
            if (SUCCEEDED(SHGetFolderPath(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, local))) {
                auto older = fs::path(local) / L"QuickNote" / L"Notes";
                if (fs::is_directory(older)) {
                    auto stage = dir.parent_path() / (L".QuickNote-" + to_wstring(GetTickCount64()));
                    if (!fs::create_directory(stage))
                        throw runtime_error("migration");
                    for (auto &f : fs::directory_iterator(older)) {
                        auto name = f.path().filename();
                        if (f.is_regular_file() && !f.is_symlink() &&
                            (lower(name.extension().wstring()) == L".txt" ||
                             lower(name.wstring()) == L"quicknote.ini"))
                            fs::copy_file(f.path(), stage / name);
                    }
                    fs::rename(stage, dir);
                }
            }
        }
        db.init(dir);
        bool full = false;
        auto rect = initial(full);
        launch(hidden, full, rect);
        if (testing)
            selfTest();
        else {
            ULONGLONG start = GetTickCount64();
            while (ready) {
                MSG msg;
                if (MsgWaitForMultipleObjects(1, &stop, FALSE, diag ? 100 : INFINITE, QS_ALLINPUT) ==
                    WAIT_OBJECT_0)
                    quit();
                if (diag && GetTickCount64() - start >= 15000)
                    quit();
                while (ready && PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
                    if (msg.message == WM_QUIT) {
                        quit();
                        break;
                    }
                    if ((msg.message == WM_KEYUP || msg.message == WM_SYSKEYUP) && msg.wParam == VK_CONTROL)
                        cycle.clear();
                    if (msg.message == WM_KEYDOWN || msg.message == WM_SYSKEYDOWN) {
                        int vk = int(msg.wParam);
                        // An IME can replace the virtual key before dispatch.
                        if (settings && record >= 0 && vk == VK_PROCESSKEY)
                            vk = MapVirtualKey((msg.lParam >> 16) & 255, MAPVK_VSC_TO_VK);
                        if (keyDown(vk, msg.lParam & (1 << 30)))
                            continue;
                    }
                    TranslateMessage(&msg);
                    DispatchMessage(&msg);
                }
            }
        }
    } catch (const exception &e) {
        if (diag)
            ofstream(fs::path(path).parent_path() / L"error.log") << e.what();
        else
            warn(L"无法打开工作目录或笔记。请检查文件编码与写入权限。");
        code = 1;
    }
    cleanup();
    Gdiplus::GdiplusShutdown(gdiplus);
    CloseHandle(stop);
    CloseHandle(mutex);
    OleUninitialize();
    return code;
}
