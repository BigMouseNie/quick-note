#pragma once
enum SettingsTab { Appearance, Modes, Shortcuts, LayoutPrefs, OtherPrefs, TabCount };
constexpr int navBase = 40, navStep = 42;
const wchar_t *const tabs[TabCount] = {L"外观", L"模式", L"快捷键", L"布局", L"其它"};
const wchar_t *const headings[TabCount] = {L"外观", L"窗口", L"全局快捷键", L"普通模式标题栏", L"保存与启动"};
void navigationIcon(HDC dc, int tab, int y, COLORREF c) {
    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
    g.TranslateTransform(px(17), px(y + 6));
    g.ScaleTransform(px(18) / 24.f, px(18) / 24.f);
    Gdiplus::Pen pen(colorOf(c), 1.8f);
    pen.SetLineJoin(Gdiplus::LineJoinRound);
    pen.SetLineCap(Gdiplus::LineCapRound, Gdiplus::LineCapRound, Gdiplus::DashCapRound);
    Gdiplus::GraphicsPath path;
    auto line = [&](int x, int y, int a, int b) {
        path.StartFigure();
        path.AddLine(x, y, a, b);
    };
    switch (tab) {
    case Appearance:
        path.AddEllipse(7, 7, 10, 10);
        line(12, 2, 12, 4);
        line(12, 20, 12, 22);
        line(2, 12, 4, 12);
        line(20, 12, 22, 12);
        line(5, 5, 6, 6);
        line(18, 18, 19, 19);
        line(18, 6, 19, 5);
        line(5, 19, 6, 18);
        break;
    case Modes: { // boxes
        for (int side : {-1, 1}) {
            auto x = [side](float offset) { return 12.f + side * offset; };
            path.StartFigure();
            path.AddLine(12.f, 19.f, x(3.97f), 21.38f);
            path.AddBezier(x(3.97f), 21.38f, x(4.6f), 21.76f, x(5.4f), 21.76f, x(6.03f), 21.38f);
            path.AddLine(x(6.03f), 21.38f, x(9.03f), 19.58f);
            path.AddBezier(x(9.03f), 19.58f, x(9.63f), 19.22f, x(10), 18.57f, x(10), 17.87f);
            path.AddLine(x(10), 17.87f, x(10), 14.63f);
            path.AddBezier(x(10), 14.63f, x(10), 13.93f, x(9.63f), 13.28f, x(9.03f), 12.92f);
            path.AddLine(x(9.03f), 12.92f, x(5), 10.5f);
            path.AddLine(x(5), 10.5f, x(5), 6.13f);
            path.AddBezier(x(5), 6.13f, x(5), 5.43f, x(4.63f), 4.78f, x(4.03f), 4.42f);
            path.AddLine(x(4.03f), 4.42f, x(1.03f), 2.62f);
            path.StartFigure();
            path.AddLine(x(4.74f), 5.15f, 12.f, 8.f);
            path.StartFigure();
            path.AddLine(x(5), 10.5f, 12.f, 13.5f);
            path.AddLine(12.f, 13.5f, x(5), 16.5f);
            path.AddLine(x(5), 16.5f, x(9.74f), 13.65f);
            path.StartFigure();
            path.AddLine(x(5), 16.5f, x(5), 21.67f);
        }
        path.StartFigure();
        path.AddBezier(10.97f, 2.62f, 11.6f, 2.24f, 12.4f, 2.24f, 13.03f, 2.62f);
        line(12, 8, 12, 19);
        break;
    }
    case Shortcuts:
        roundedPath(path, 2, 5, 20, 14, 2);
        for (int x : {6, 10, 14, 18})
            for (int k : {9, 12})
                line(x, k, x + 1, k);
        line(8, 15, 16, 15);
        break;
    case LayoutPrefs:
        roundedPath(path, 3, 3, 18, 18, 2); // panels-top-left
        line(3, 9, 21, 9);
        line(9, 9, 9, 21);
        break;
    case OtherPrefs:
        // settings-2
        line(14, 17, 5, 17);
        line(19, 7, 10, 7);
        path.StartFigure();
        path.AddEllipse(14, 14, 6, 6);
        path.StartFigure();
        path.AddEllipse(4, 4, 6, 6);
        break;
    }
    g.DrawPath(&pen, &path);
}
void drawNavigation(HDC dc) {
    POINT cursor;
    GetCursorPos(&cursor);
    ScreenToClient(settings, &cursor);
    fill(dc, box(5, 39, 102, 370), panel, 7);
    for (int i = 0; i < TabCount; i++) {
        int y = 49 + i * navStep;
        RECT r = box(10, y, 97, y + 30);
        options.push_back({navBase + i, r, L""});
        bool active = i == settingPage;
        if (active || PtInRect(&r, cursor))
            fill(dc, r, active ? tint : rule, 6);
        if (active)
            fill(dc, box(10, y + 7, 13, y + 23), accent, 2);
        navigationIcon(dc, i, y, active ? accent : muted);
        label(dc, tabs[i], box(42, y, 96, y + 30), active ? accent : ink, active ? boldFont : ui);
    }
}
