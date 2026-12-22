#pragma once
int lineTop(int index) {
    return LineLayout{}.topAt(index);
}
void verify(bool b, const char *name) {
    if (!b)
        throw runtime_error(name);
}
void pump() {
    MSG msg;
    while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
}
void snap(HWND h, S name) {
    RECT r;
    GetClientRect(h, &r);
    auto dc = GetDC(h), mem = CreateCompatibleDC(dc);
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = 40;
    bi.bmiHeader.biWidth = r.right;
    bi.bmiHeader.biHeight = -r.bottom;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    void *bits;
    auto bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    auto old = SelectObject(mem, bmp);
    render(h, mem);
    if (h == win)
        printChildren(mem);
    GdiFlush();
    if (h == win && alpha() < 100) {
        auto pixels = static_cast<DWORD *>(bits);
        vector<DWORD> lower(pixels, pixels + r.right * r.bottom);
        verify(presentInk(mem, pixels, r.right, r.bottom), "ink layer");
        for (const auto &item : floatingButtons) {
            if (item.background != CLR_INVALID)
                continue;
            int soft = 0;
            for (int y = item.rect.top; y < item.rect.bottom; ++y)
                for (int x = item.rect.left; x < item.rect.right; ++x) {
                    auto index = y * r.right + x;
                    int coverage = pixels[index] >> 24;
                    verify((lower[index] & 0xffffff) == rgbPixel(bg), "single icon layer");
                    if (coverage > 0 && coverage < 255)
                        soft++;
                }
            verify(soft >= 5, "antialiased button");
        }
        auto verifyHint = [&](RECT region) {
            int solid = 0, partial = 0;
            for (int y = region.top; y < region.bottom; ++y)
                for (int x = region.left; x < region.right; ++x) {
                    auto index = y * r.right + x;
                    verify((lower[index] & 0xffffff) == rgbPixel(bg), "single hint layer");
                    int a = pixels[index] >> 24;
                    solid += a >= 230;
                    partial += a > 0 && a < 230;
                }
            verify(solid > 20 && partial > 20, "sharp hint");
        };
        if (!IsRectEmpty(&passBounds))
            verifyHint(passBounds);
        if (IsWindowVisible(field) && !GetWindowTextLength(field)) {
            RECT input;
            GetClientRect(field, &input);
            MapWindowPoints(field, win, (POINT *)&input, 2);
            verifyHint(input);
        }
        if (finder.visible) {
            RECT area = finder.bounds();
            InflateRect(&area, -px(7), -px(7));
            for (int y = area.top; y < area.bottom; ++y)
                for (int x = area.left; x < area.right; ++x)
                    verify((pixels[y * r.right + x] >> 24) == 255, "opaque find and replace surface");
        }
        int edges = 0;
        for (int i = 0; i < r.right * r.bottom; ++i) {
            DWORD upper = pixels[i], out = 0;
            int a = upper >> 24;
            if (a > 0 && a < 255)
                edges++;
            for (int shift : {0, 8, 16}) {
                int channel = (upper >> shift) & 255;
                verify(channel <= a, "premultiplied layer");
                int below =
                    (((lower[i] >> shift) & 255) * alpha() + ((0x0078d7 >> shift) & 255) * (100 - alpha())) /
                    100;
                out |= DWORD(channel + below * (255 - a) / 255) << shift;
            }
            pixels[i] = out;
        }
        verify(edges > 100, "antialiasing");
    }
    // Off-screen captures bypass the OS window region. Mask the clipped corners.
    auto mask = CreateRectRgn(0, 0, 0, 0);
    if (GetWindowRgn(h, mask) == COMPLEXREGION) {
        for (int y = 0; y < px(cornerRadius); y++)
            for (int x = 0; x < px(cornerRadius); x++)
                for (int u : {x, int(r.right) - 1 - x})
                    for (int v : {y, int(r.bottom) - 1 - y})
                        if (!PtInRegion(mask, u, v)) {
                            auto edge = cornerMask().edge(x, y);
                            DWORD composite = 0;
                            for (int shift : {0, 8, 16}) {
                                int lower = (0x0078d7 >> shift) & 255;
                                int upper = (edge >> shift) & 255;
                                composite |= DWORD(upper + lower * (255 - (edge >> 24)) / 255) << shift;
                            }
                            static_cast<DWORD *>(bits)[v * r.right + u] = composite;
                        }
    }
    DeleteObject(mask);
    BITMAPFILEHEADER head{};
    head.bfType = 0x4d42;
    head.bfOffBits = sizeof(head) + 40;
    head.bfSize = head.bfOffBits + 4 * r.right * r.bottom;
    ofstream out(db.dir.parent_path() / (name + L".bmp"), ios::binary);
    out.write((char *)&head, sizeof(head));
    out.write((char *)&bi.bmiHeader, 40);
    out.write((char *)bits, head.bfSize - head.bfOffBits);
    SelectObject(mem, old);
    DeleteObject(bmp);
    DeleteDC(mem);
    ReleaseDC(h, dc);
}
void selfTest() {
    pump();
    beginName();
    pump();
    verify(!editorCaret.owner, "no custom caret over selection");
    SetWindowText(field, L"会议.TXT");
    confirm();
    verify(db.current == L"会议.txt", "create");
    SendMessage(edit, EM_REPLACESEL, TRUE, (LPARAM)L"周五下午三点开会\r\n带上新版原型\r\n确认上线时间。");
    verify(dirty && starts.size() == 3, "dirty edit");
    auto deadline = GetTickCount64() + 1800;
    while (dirty && GetTickCount64() < deadline) {
        pump();
        Sleep(15);
    }
    verify(!dirty, "timer save");
    SendMessage(edit, EM_SETSEL, 0, 2);
    auto rightClickView = viewportPosition();
    auto rightClickText = document();
    LPARAM target = MAKELPARAM(px(110), px(40));
    SendMessage(edit, WM_RBUTTONDOWN, MK_RBUTTON, target);
    SendMessage(edit, WM_RBUTTONUP, 0, target);
    SendMessage(edit, WM_RBUTTONDBLCLK, MK_RBUTTON, target);
    SendMessage(edit, WM_RBUTTONUP, 0, target);
    SendMessage(edit, WM_CONTEXTMENU, (WPARAM)edit, -1);
    pump();
    auto unchangedSelection = finder.selection();
    verify(unchangedSelection.cpMin == 0 && unchangedSelection.cpMax == 2 && !dirty &&
               document() == rightClickText && viewportPosition().y == rightClickView.y,
           "editor ignores right click");
    SendMessage(edit, EM_SETSEL, indexedLength, indexedLength);
    SendMessage(edit, WM_VSCROLL, SB_BOTTOM, 0);
    pump();
    verify(lineTop(2) >= 0 && lineTop(2) < editorRowHeight(), "three lines scroll");
    verify(track(SB_VERT).travel > 0, "three lines thumb");
    SendMessage(edit, WM_VSCROLL, SB_TOP, 0);
    pump();
    verify(readFile(db.dir / db.current) == L"周五下午三点开会\r\n带上新版原型\r\n确认上线时间。", "unicode");
    verify(db.list(L"原型").size() == 1, "search");
    setDrawer(true);
    slide = drawerWidth();
    layout();
    pump();
    listPointer = {-1, -1};
    verify(db.group[0] == Names{L"menu"} && db.group[1] == Names{L"pass", L"pin", L"settings", L"hide"} &&
               db.group[2] == Names{L"minimize", L"maximize", L"mini"},
           "default header");
    snap(win, L"drawer");
    POINT more{px(slide - 25), px(listY() + 16)};
    verify(findHit(hits, more) == 1000, "hidden actions");
    listPointer = more;
    snap(win, L"hover");
    verify(findHit(hits, more) == 1001, "hover actions");
    listPointer = {-1, -1};
    auto menuClick = [](int i) {
        auto r = notePopup.row(i);
        POINT p{(r.left + r.right) / 2, (r.top + r.bottom) / 2};
        MapWindowPoints(notePopup.handle, win, &p, 1);
        return MAKELPARAM(p.x, p.y);
    };
    auto right = MAKELPARAM(px(58), px(listY() + 36 + 16));
    SendMessage(win, WM_RBUTTONDOWN, MK_RBUTTON, right);
    SendMessage(win, WM_RBUTTONUP, 0, right);
    pump();
    verify(notePopup.handle && GetCapture() == win && menuNote == L"未命名.txt" && db.current == L"会议.txt",
           "right-click menu");
    SendMessage(win, WM_MOUSEMOVE, 0, menuClick(1));
    snap(notePopup.handle, L"note-menu");
    keyDown(VK_ESCAPE, false);
    verify(!notePopup.handle && !GetCapture() && drawer, "menu cancel");
    auto dots = MAKELPARAM(px(slide - 25), px(listY() + 36 + 16));
    SendMessage(win, WM_MOUSEMOVE, 0, dots);
    UpdateWindow(win);
    SendMessage(win, WM_LBUTTONDOWN, MK_LBUTTON, dots);
    SendMessage(win, WM_LBUTTONUP, 0, dots);
    verify(notePopup.handle && menuNote == L"未命名.txt", "ellipsis menu");
    SendMessage(win, WM_LBUTTONDOWN, MK_LBUTTON, menuClick(0));
    verify(!notePopup.handle && editingName && renameTarget == L"未命名.txt" && drawer, "menu rename");

    SetWindowText(field, L"项目计划");
    confirm();
    verify(db.current == L"会议.txt" && fs::exists(db.dir / L"项目计划.txt"), "background rename");
    setDrawer(false);
    slide = 0;
    layout();
    pump();
    auto checkPin = [&](bool over, bool clicked = false) {
        hover = (over || clicked) ? 2 : -1;
        if (clicked) {
            auto hit = find_if(hits.begin(), hits.end(), [](auto &h) { return h.id == 2; });
            verify(hit != hits.end(), "pin hit");
            auto r = hit->r;
            auto pt = MAKELPARAM((r.left + r.right) / 2, (r.top + r.bottom) / 2);
            SendMessage(win, WM_LBUTTONDOWN, MK_LBUTTON, pt);
            verify(!db.pin, "unpin");
            SendMessage(win, WM_LBUTTONDOWN, MK_LBUTTON, pt);
            verify(db.pin && clickedTitle == 2, "repin");
        }
        snap(win, over ? L"pin-hover" : L"editor");
        for (auto &hit : hits)
            if (hit.id == 2) {
                if (alpha() == 100) {
                    auto dc = GetDC(win);
                    render(win, dc);
                    auto color = GetPixel(dc, hit.r.left + px(4), (hit.r.top + hit.r.bottom) / 2);
                    ReleaseDC(win, dc);
                    verify(color == (over ? rule : bg), "opaque pin hover");
                } else {
                    auto button = find_if(floatingButtons.begin(), floatingButtons.end(),
                                          [](auto &b) { return b.id == 2; });
                    verify(button != floatingButtons.end() && button->foreground == accent &&
                               button->background == (over ? rule : CLR_INVALID),
                           "layered pin hover");
                }
                return;
            }
        verify(false, "missing pin");
    };
    verify(db.pin, "default pinned");
    checkPin(true);
    checkPin(false, true);
    SendMessage(win, WM_MOUSELEAVE, 0, 0);
    checkPin(true);
    checkPin(false);
    db.opacity = 50;
    applyWindow();
    chooseTheme(2);
    pump();
    checkPin(true);
    checkPin(false, true);
    SendMessage(win, WM_MOUSELEAVE, 0, 0);
    checkPin(true);
    checkPin(false);
    snap(win, L"blue");
    auto oldPassOpacity = db.passOpacity;
    bool oldOverride = db.overrideAlpha;
    for (int theme : {0, 1}) {
        chooseTheme(theme);
        setDrawer(true);
        slide = drawerWidth();
        layout();
        pump();
        BYTE barAlpha = 0;
        verify(editorCaret.owner == field &&
                   GetLayeredWindowAttributes(editorCaret.bar, nullptr, &barAlpha, nullptr) &&
                   barAlpha == 255 && alpha() == 50,
               "opaque search caret");
        snap(win, L"search" + to_wstring(theme));
        SendMessage(win, WM_RBUTTONDOWN, MK_RBUTTON, right);
        verify(notePopup.handle && menuNote == L"项目计划.txt", "themed right-click");
        keyDown(VK_DOWN, false);
        snap(notePopup.handle, L"menu" + to_wstring(theme));
        SendMessage(win, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(px(12), px(10)));
        verify(!notePopup.handle && drawer && db.current == L"会议.txt", "menu outside click");
        SetWindowText(field, L"会议");
        pump();
        snap(win, L"query" + to_wstring(theme));
        setDrawer(false);
        slide = 0;
        layout();
        hot[1] = true;
        db.overrideAlpha = true;
        db.passOpacity = 25;
        togglePass();
        pump();
        snap(win, L"pass" + to_wstring(theme));
        verify(!IsRectEmpty(&passBounds) && passBounds.left >= titleText.right, "pass hint space");
        togglePass();
        hot[1] = false;
    }
    db.passOpacity = oldPassOpacity;
    db.overrideAlpha = oldOverride;
    db.opacity = 60;
    applyWindow();
    for (int theme = 0; theme < 9; ++theme) {
        inkReady = false;
        chooseTheme(theme);
        pump();
        BYTE opacity = 0;
        DWORD flags = 0;
        verify(GetLayeredWindowAttributes(win, nullptr, &opacity, &flags) && opacity == 153 &&
                   db.opacity == 60 && inkReady && IsWindowVisible(overlay),
               "theme opacity");
        verify(InkBlend().pixel(rgbPixel(bg), true) == 0, "transparent paper");
    }
    db.opacity = 100;
    chooseTheme(1);
    applyWindow();
    pump();
    auto checkFrame = []() {
        RECT r;
        GetClientRect(win, &r);
        HDC dc = GetWindowDC(win);
        bool ok = true;
        for (int i = 0; i < 5; i++) {
            COLORREF expected = i ? bg : rule;
            ok = ok && GetPixel(dc, i, 80) == expected && GetPixel(dc, r.right - 1 - i, 80) == expected &&
                 GetPixel(dc, 100, i) == expected && GetPixel(dc, 100, r.bottom - 1 - i) == expected;
        }
        ReleaseDC(win, dc);
        verify(ok, "activation frame");
    };
    auto rounded = [](HWND h) {
        HRGN region = CreateRectRgn(0, 0, 0, 0);
        RECT r;
        GetClientRect(h, &r);
        bool ok = GetWindowRgn(h, region) == COMPLEXREGION && !PtInRegion(region, 0, 0) &&
                  !PtInRegion(region, r.right - 1, r.bottom - 1) && PtInRegion(region, 0, r.bottom / 2) &&
                  PtInRegion(region, r.right - 1, r.bottom / 2);
        DeleteObject(region);
        return ok;
    };
    for (int i = 0; i < 9; i++) {
        chooseTheme(i);
        pump();
        verify(rounded(win), "main corners");
        checkFrame();
        openSettings();
        pump();
        verify(rounded(settings), "settings corners");
        for (auto &edge : {mainEdges, settingsEdges}) {
            verify(edge.lastColor == rule && IsWindowVisible(edge.strips[0]) &&
                       IsWindowVisible(edge.strips[1]),
                   "visible edge strips");
        }
        checkFrame();
        dismiss();
        pump();
        checkFrame();
        if (i == 1) {
            snap(win, L"graphite");
            db.opacity = 50;
            applyWindow();
            pump();
            verify(rounded(overlay), "ink corners");
            snap(win, L"graphite50");
            db.opacity = 100;
            applyWindow();
        }
    }
    ShowWindow(win, SW_MAXIMIZE);
    pump();
    verify(IsZoomed(win) && !rounded(win) && !IsWindowVisible(mainEdges.strips[0]), "maximize corners");
    ShowWindow(win, SW_RESTORE);
    pump();
    verify(!IsZoomed(win) && rounded(win), "restore corners");
    checkFrame();
    chooseTheme(0);
    applyWindow();
    openSettings();
    verify(!IsWindowEnabled(win), "modal");
    auto clickSettings = [](int x, int y) {
        auto p = MAKELPARAM(px(x), px(y));
        SendMessage(settings, WM_LBUTTONDOWN, MK_LBUTTON, p);
        SendMessage(settings, WM_LBUTTONUP, 0, p);
        pump();
    };
    pump();
    clickSettings(450, 94);
    verify(appearanceList.id == 9, "theme dropdown");
    snap(settings, L"themes");
    clickSettings(450, 94);
    verify(!appearanceList.id && db.theme == 0, "theme collapse");
    clickSettings(450, 94);
    clickSettings(409, 154);
    verify(!appearanceList.id && db.theme == 1 && sliding < 0, "theme select");
    verify(settingPage == Appearance, "combined appearance settings");
    snap(settings, L"dark-font");
    clickSettings(260, 132);
    verify(appearanceList.id == 10, "font dropdown");
    snap(settings, L"font-list");
    clickSettings(260, 132);
    verify(!appearanceList.id, "font collapse");
    clickSettings(260, 132);
    int oldFont = chosen;
    keyDown(VK_END, false);
    keyDown(VK_RETURN, false);
    verify(chosen == int(fonts.size()) - 1 && !appearanceList.id, "keyboard select");
    clickSettings(260, 132);
    appearanceList.select(oldFont);
    clickSettings(45, 64);
    clickSettings(450, 94);
    keyDown(VK_ESCAPE, false);
    verify(settings && !appearanceList.id && db.theme == 1, "dropdown escape");
    clickSettings(450, 94);
    clickSettings(157, 92);
    verify(!appearanceList.id, "outside click");
    chooseTheme(0);
    for (int i = 0; i < TabCount; i++) {
        clickSettings(45, 64 + i * navStep);
        verify(settingPage == i, "settings navigation");
        pump();
        snap(settings, L"settings" + to_wstring(i));
        for (int id : {15, 16, 17, 18, 27})
            verify(any_of(options.begin(), options.end(), [id](auto &item) { return item.id == id; }) ==
                       (i == (id <= 16 ? Appearance : OtherPrefs)),
                   "other settings grouping");
    }
    clickSettings(45, 64 + Modes * navStep);
    bool wasEnabled = db.overrideAlpha;
    if (wasEnabled)
        clickSettings(470, 307);
    int savedOpacity = db.passOpacity;
    verify(!db.overrideAlpha && findHit(options, POINT{px(300), px(340)}) < 0, "disabled pass slider");
    clickSettings(savedOpacity > 50 ? 250 : 430, 340);
    verify(db.passOpacity == savedOpacity && sliding == -1, "disabled slider ignored click");
    snap(settings, L"disabled");
    clickSettings(470, 307);
    verify(db.overrideAlpha && findHit(options, POINT{px(300), px(340)}) == 14 &&
               db.passOpacity == savedOpacity,
           "restored pass slider");
    if (!wasEnabled)
        clickSettings(470, 307);
    settingPage = LayoutPrefs;
    invalidate(settings);
    pump();
    auto snow = find_if(options.begin(), options.end(), [](auto &o) { return o.id == 107; });
    verify(snow != options.end() && snow->r.top >= px(269), "snowflake hidden");
    RECT snowTile = snow->r;
    SendMessage(settings, WM_LBUTTONDOWN, MK_LBUTTON,
                MAKELPARAM((snowTile.left + snowTile.right) / 2, (snowTile.top + snowTile.bottom) / 2));
    SendMessage(settings, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(px(270), px(215)));
    SendMessage(settings, WM_LBUTTONUP, 0, MAKELPARAM(px(270), px(215)));
    pump();
    verify(db.group[1][3] == L"mini", "drag snowflake to right");
    dismiss();
    pump();
    Store custom;
    custom.init(db.dir);
    verify(custom.group[1] == db.group[1], "restore custom snowflake position");
    custom.parseGroups(L"pin,menu|settings,minimize,maximize,hide");
    verify(custom.group[0] == Names{L"pin", L"menu"} && custom.group[2] == Names{L"pass", L"mini"},
           "legacy layout");
    snap(win, L"snowflake");
    auto button = find_if(hits.begin(), hits.end(), [](auto &b) { return b.id == 7; });
    verify(button != hits.end(), "snowflake on title bar");
    auto pt = MAKELPARAM((button->r.left + button->r.right) / 2, (button->r.top + button->r.bottom) / 2);
    SendMessage(win, WM_LBUTTONDOWN, MK_LBUTTON, pt);
    SendMessage(win, WM_LBUTTONUP, 0, pt);
    pump();
    verify(db.mini && hits.size() == 1 && hits.front().id == 7, "mini return button");
    auto miniButton = MAKELPARAM(px(20), px(14));
    SendMessage(win, WM_LBUTTONDOWN, MK_LBUTTON, miniButton);
    SendMessage(win, WM_LBUTTONUP, 0, miniButton);
    pump();
    verify(!db.mini, "return to normal");
    openSettings();
    pump();
    clickSettings(45, 64 + Modes * navStep);
    clickSettings(463, 233);
    dismiss();
    pump();
    Store minimalConfig;
    minimalConfig.init(db.dir);
    verify(!minimalConfig.miniSnow, "save hidden mini button");
    mini();
    pump();
    verify(db.mini && hits.empty(), "hidden mini return button");
    openSettings();
    pump();
    clickSettings(463, 233);
    dismiss();
    pump();
    verify(db.mini && hits.size() == 1, "show mini button");
    auto showTray = []() {
        trayPopup.open({640, 470});
        pump();
        verify(trayPopup.handle && IsWindowVisible(trayPopup.handle), "tray opened");
    };
    auto selectTray = [](int i) {
        auto row = trayPopup.row(i);
        LPARAM pos = MAKELPARAM((row.left + row.right) / 2, (row.top + row.bottom) / 2);
        SendMessage(trayPopup.handle, WM_LBUTTONDOWN, MK_LBUTTON, pos);
        SendMessage(trayPopup.handle, WM_LBUTTONUP, 0, pos);
        pump();
        verify(!trayPopup.handle, "tray dismissed");
    };
    SendMessage(win, trayMsg, 1, WM_RBUTTONUP);
    pump();
    verify(trayPopup.handle && IsWindowVisible(trayPopup.handle), "tray right click");
    keyDown(VK_ESCAPE, false);
    verify(!trayPopup.handle, "tray escape");
    showTray();
    SendMessage(trayPopup.handle, WM_ACTIVATE, WA_INACTIVE, 0);
    pump();
    verify(!trayPopup.handle, "tray deactivate");
    hot[0] = hot[1] = true;
    showTray();
    verify(trayPopup.checked(TrayPopup::Mini) && trayPopup.checked(TrayPopup::Pin), "checked flags");
    verify(trayPopup.menuWidth <= 160 && trayPopup.menuHeight == 140, "compact tray");
    snap(trayPopup.handle, L"tray");
    selectTray(TrayPopup::Mini);
    verify(!db.mini, "tray exit mini");
    hideNote();
    showTray();
    selectTray(TrayPopup::Pin);
    verify(!db.pin && !IsWindowVisible(win) && !(GetWindowLong(win, GWL_EXSTYLE) & WS_EX_TOPMOST),
           "tray unpin hidden");
    showTray();
    selectTray(TrayPopup::Show);
    verify(IsWindowVisible(win), "tray show");
    showTray();
    selectTray(TrayPopup::Pin);
    verify(db.pin && (GetWindowLong(win, GWL_EXSTYLE) & WS_EX_TOPMOST), "tray pin");
    chooseTheme(1);
    showTray();
    selectTray(TrayPopup::Pass);
    verify(pass, "tray pass");
    showTray();
    snap(trayPopup.handle, L"tray-dark");
    selectTray(TrayPopup::Pass);
    verify(!pass, "tray restore");
    hot[0] = hot[1] = false;
    chooseTheme(0);
    showTray();
    selectTray(TrayPopup::Settings);
    verify(settings != nullptr, "tray settings");
    settingPage = LayoutPrefs;
    for (int i = 0; i < actionCount; i++)
        moveAction(i, 1, int(db.group[1].size()));
    pump();
    verify(db.group[1].size() == 8, "all eight on right");
    snap(settings, L"all-eight");
    int tiles = 0;
    for (const auto &o : options)
        if (o.id >= 100 && o.r.top > px(110)) {
            verify(o.r.right <= px(493), "tile within layout");
            ++tiles;
        }
    verify(tiles == 8, "eight layout tiles");
    settingAction(25);
    pump();
    verify(db.group[1].size() == 4 && db.group[2].size() == 3, "reset layout");
    auto item =
        find_if(options.begin(), options.end(), [](auto &o) { return o.id == 102 && o.r.top > px(110); });
    verify(item != options.end(), "layout pin tile");
    RECT from = item->r;
    for (bool preview : {true, false}) {
        auto hit = find_if(options.begin(), options.end(),
                           [&](auto &o) { return o.id == 102 && (o.r.top < px(110)) == preview; });
        verify(hit != options.end(), "layout grab source");
        auto r = hit->r;
        int x = (r.left + r.right) / 2 + px(2), y = preview ? (r.top + r.bottom) / 2 : r.bottom - px(7);
        SendMessage(settings, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(x, y));
        SendMessage(settings, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(x + 12, y - 20));
        auto iconPosition = followPointer(dragIcon), textPosition = followPointer(dragLabel);
        verify(iconPosition.left == dragIcon.left + 12 && iconPosition.top == dragIcon.top - 20 &&
                   textPosition.left == dragLabel.left + 12 && textPosition.top == dragLabel.top - 20,
               "grab point motion");
        keyDown(VK_ESCAPE, false);
        pump();
        verify(dragAction < 0 && !GetCapture(), "cancel drag");
    }
    SendMessage(settings, WM_LBUTTONDOWN, MK_LBUTTON,
                MAKELPARAM((from.left + from.right) / 2, (from.top + from.bottom) / 2));
    auto originIcon = followPointer(dragIcon);
    verify(EqualRect(&originIcon, &dragIcon), "no drag jump");
    auto dest = MAKELPARAM(px(125), px(150));
    SendMessage(settings, WM_MOUSEMOVE, MK_LBUTTON, dest);
    verify(dragAction == 2 && dragSide == 0 && dragAt == 0, "drag pin");
    auto floating = followPointer(dragIcon);
    verify(floating.left - dragIcon.left == px(125) - grabPoint.x &&
               floating.top - dragIcon.top == px(150) - grabPoint.y,
           "cursor offset");
    snap(settings, L"drag-pin");
    SendMessage(settings, WM_LBUTTONUP, 0, dest);
    verify(dragAction < 0 && !GetCapture(), "drag end");
    verify(db.group[0].front() == L"pin", "reorder");
    dismiss();
    verify(IsWindowEnabled(win), "close");
    db.theme = 7;
    palette();
    applyFont();
    applyWindow();
    auto checkResize = [] {
        RECT r{};
        GetClientRect(win, &r);
        auto hitAt = [&](int x, int y) {
            POINT p{x < 0 ? r.right - 1 - px(-x) : px(x), y < 0 ? r.bottom - 1 - px(-y) : px(y)};
            ClientToScreen(win, &p);
            return SendMessage(win, WM_NCHITTEST, 0, MAKELPARAM(p.x, p.y));
        };
        verify(hitAt(7, 7) == HTTOPLEFT && hitAt(-7, 7) == HTTOPRIGHT && hitAt(7, -7) == HTBOTTOMLEFT &&
                   hitAt(-7, -7) == HTBOTTOMRIGHT,
               "diagonal resize targets");
        verify(hitAt(12, 3) == HTTOP && hitAt(12, -3) == HTBOTTOM && hitAt(3, 12) == HTLEFT &&
                   hitAt(-3, 12) == HTRIGHT,
               "straight resize targets");
    };
    checkResize();
    mini();
    pump();
    checkResize();
    snap(win, L"mini");
    POINT grip{px(width(win) / 2), px(8)};
    auto gripDC = GetDC(win);
    verify(GetPixel(gripDC, grip.x, grip.y) == bg, "plain mini header");
    ReleaseDC(win, gripDC);
    ClientToScreen(win, &grip);
    verify(SendMessage(win, WM_NCHITTEST, 0, MAKELPARAM(grip.x, grip.y)) == HTCAPTION, "mini drag area");
    mini();
    togglePass();
    verify(pass && (GetWindowLong(win, GWL_EXSTYLE) & WS_EX_TRANSPARENT), "pass");
    togglePass();
    Store saved;
    saved.init(db.dir);
    verify(saved.current == db.current && saved.group[0][0] == L"pin", "reload");
    writeFile(db.dir / db.current, L"external", true);
    SendMessage(edit, EM_REPLACESEL, TRUE, (LPARAM)L"修改");
    verify(save() && readFile(db.dir / L"会议.txt") == L"external" && db.current != L"会议.txt", "conflict");
    int oldSize = db.size;
    SendMessage(edit, WM_MOUSEWHEEL, MAKEWPARAM(MK_CONTROL, -120), 0);
    verify(db.opacity == 95 && db.size == oldSize && IsWindowVisible(overlay), "ctrl wheel");
    SendMessage(edit, WM_MOUSEWHEEL, MAKEWPARAM(MK_CONTROL, 120), 0);
    verify(db.opacity == 100 && !IsWindowVisible(overlay), "restore opacity");
    SetWindowPos(win, nullptr, 0, 0, px(380), px(300), SWP_NOMOVE | SWP_NOACTIVATE | SWP_NOZORDER);
    setDrawer(true);
    slide = drawerWidth();
    layout();
    pump();
    POINT hit{px(70), px(listY() + 12)};
    ClientToScreen(win, &hit);
    verify(leftEdge() == 0 && editLeft() < slide, "narrow drawer");
    setDrawer(false);
    slide = 0;
    layout();
    for (int t = 0; t < 9; t++) {
        db.theme = t;
        palette();
        applyFont();
        applyWindow();
    }
    db.theme = 0;
    palette();
    applyFont();
    applyWindow();
    geometry();
    bool maximized = false;
    RECT actual;
    GetWindowRect(win, &actual);
    auto savedRect = initial(maximized);
    verify(EqualRect(&actual, &savedRect), "geometry");
    verify(titleName(L"未命名 4.txt") == L"未命名4.txt" && titleName(L"计划 4.txt") == L"计划 4.txt",
           "legacy title");
    int normalSize = db.size;
    db.size = 19;
    applyFont();
    layout();
    SetFocus(edit);
    auto enter = []() {
        SendMessage(edit, WM_KEYDOWN, VK_RETURN, 0x1c0001);
        SendMessage(edit, WM_CHAR, VK_RETURN, 0x1c0001);
        SendMessage(edit, WM_KEYUP, VK_RETURN, 0xc01c0001);
        pump();
    };
    auto checkLast = [](int count) {
        verify(int(starts.size()) == count && trailingBreak, "empty final line");
        int y = lineTop(count - 1);
        verify(y > lineTop(count - 2), "distinct final line number");
        POINT pt{};
        verify(GetCaretPos(&pt) && abs(y - pt.y) <= 2, "empty line follows caret");
    };
    writeFile(db.dir / L"行号测试.txt",
              L"项目计划\r\n需求整理\r\n原型设计\r\n界面开发\r\n功能验证\r\n体验优化\r\n检查文档\r\n整理反馈"
              L"\r\n发布准备",
              false);
    verify(load(L"行号测试.txt") && starts.size() == 9, "nine lines");
    SendMessage(edit, WM_VSCROLL, SB_BOTTOM, 0);
    pump();
    verify(track(SB_VERT).travel > 0, "short note scrollbar");
    verify(lineTop(8) >= 0 && lineTop(8) < editorRowHeight(), "short note scroll past end");
    SendMessage(edit, WM_VSCROLL, SB_TOP, 0);
    pump();
    enter();
    checkLast(10);
    verify(editorCaret.owner == edit && IsWindowVisible(editorCaret.bar), "active text caret");
    POINT insertion{};
    GetCaretPos(&insertion);
    ClientToScreen(edit, &insertion);
    RECT bar;
    GetWindowRect(editorCaret.bar, &bar);
    verify(bar.left == insertion.x && bar.top == insertion.y && bar.right - bar.left >= px(2),
           "caret width and position");
    auto oldTheme = db.theme;
    for (int theme : {0, 1, 6}) {
        db.theme = theme;
        palette();
        pump();
        HDC dc = GetDC(editorCaret.bar);
        auto pixel = GetPixel(dc, 0, 0);
        ReleaseDC(editorCaret.bar, dc);
        verify(pixel == accent, "theme caret color");
    }
    db.theme = oldTheme;
    palette();
    pump();
    snap(win, L"line10");
    enter();
    checkLast(11);
    SendMessage(edit, WM_CHAR, 'A', 1);
    pump();
    verify(!trailingBreak && lineTop(10) > lineTop(9), "type after enter");
    db.wrap = false;
    applyFont();
    enter();
    checkLast(12);
    verify(save() && load(L"行号测试.txt"), "reload empty line");
    pump();
    checkLast(12);
    int finalY = lineTop(11);
    openSettings();
    pump();
    verify(lineTop(11) == finalY, "unfocused empty line");
    dismiss();
    db.wrap = true;
    applyFont();
    SendMessage(edit, EM_REPLACESEL, TRUE, (LPARAM)S(120, L'W').c_str());
    SendMessage(edit, WM_VSCROLL, SB_BOTTOM, 0);
    pump();
    verify(lineTop(11) < 0 && abs(charPoint(indexedLength - 1).y) < editorRowHeight(),
           "wrapped last visual row");
    enter();
    checkLast(13);
    verify(lineTop(12) - lineTop(11) > px(2 * db.size), "wrap before empty line");
    for (int i = 14; i <= 40; i++)
        enter();
    checkLast(40);
    openSettings();
    pump();
    int endY = lineTop(39);
    auto initialOpacity = db.opacity;
    for (int theme : {1, 6, 0}) {
        db.opacity = 50;
        chooseTheme(theme);
        pump();
        verify(lineTop(39) == endY && lineTop(39) > lineTop(38), "theme preserves last empty line");
    }
    db.opacity = initialOpacity;
    applyWindow();
    dismiss();
    SetFocus(edit);
    pump();
    for (int opacity : {100, 50, 10}) {
        db.opacity = opacity;
        applyWindow();
        SendMessage(edit, WM_SETCURSOR, (WPARAM)edit, MAKELPARAM(HTCLIENT, WM_MOUSEMOVE));
        verify(textPointer.handle && GetCursor() == textPointer.handle, "opaque editor pointer");
    }
    db.opacity = initialOpacity;
    applyWindow();
    {
        HDC screen = GetDC(edit), surface = CreateCompatibleDC(screen);
        int w = GetSystemMetrics(SM_CXCURSOR), h = GetSystemMetrics(SM_CYCURSOR);
        auto image = CreateCompatibleBitmap(screen, w, h);
        auto original = SelectObject(surface, image);
        for (auto base : {BLACKNESS, WHITENESS}) {
            PatBlt(surface, 0, 0, w, h, base);
            DrawIconEx(surface, 0, 0, textPointer.get(), w, h, 0, nullptr, DI_NORMAL);
            verify(GetRValue(GetPixel(surface, w / 2, h / 2)) < 40 &&
                       GetRValue(GetPixel(surface, w / 2 + (max(2, MulDiv(w, 2, 32)) + 1) / 2, h / 2)) > 240,
                   "pointer dark core and light edge");
        }
        SelectObject(surface, original);
        DeleteObject(image);
        DeleteDC(surface);
        ReleaseDC(edit, screen);
    }
    // Simulate an IME inserting preedit text before notifying the parent.
    int anchor = starts[31];
    SendMessage(edit, EM_SETSEL, anchor, anchor);
    compositionStart = anchor;
    loading = true;
    S preedit = L"函数调用(a, b) a's'd'd'd'd'd'd'd";
    SendMessage(edit, EM_REPLACESEL, FALSE, (LPARAM)preedit.c_str());
    pump();
    verify(LineLayout{}.rowAt(anchor + int(preedit.size())) == 31, "preedit line index");
    for (int i = 32; i < 40; i++)
        verify(lineTop(i) > lineTop(i - 1), "preedit line spacing");
    SendMessage(edit, EM_SETSEL, anchor, anchor + int(preedit.size()));
    SendMessage(edit, EM_REPLACESEL, FALSE, (LPARAM)L"");
    compositionStart = -1;
    loading = false;
    SendMessage(edit, EM_SETSEL, indexedLength, indexedLength);
    pump();
    checkLast(40);
    for (int i = 41; i <= 50; i++)
        enter();
    auto backspace = []() {
        SendMessage(edit, WM_KEYDOWN, VK_BACK, 0xe0001);
        SendMessage(edit, WM_CHAR, VK_BACK, 0xe0001);
        SendMessage(edit, WM_KEYUP, VK_BACK, 0xc00e0001);
    };
    int bottomBefore = viewportPosition().y;
    backspace();
    pump();
    verify(starts.size() == 49 && viewportPosition().y == bottomBefore, "delete at natural bottom");
    enter();
    verify(starts.size() == 50 && viewportPosition().y == bottomBefore, "enter at natural bottom");
    auto textBeforeScroll = document();
    auto oldWords = words;
    int rowHeight = editorRowHeight();
    SendMessage(edit, WM_VSCROLL, SB_BOTTOM, 0);
    pump();
    verify(lineTop(49) >= 0 && lineTop(49) < rowHeight && document() == textBeforeScroll &&
               starts.size() == 50 && words == oldWords,
           "scroll past end without text");
    scrollToRow(lastRowOffset() - rowHeight * 4);
    pump();
    int beforeDelete = viewportPosition().y;
    snap(win, L"scroll-space");
    backspace();
    pump();
    verify(starts.size() == 49 && viewportPosition().y == beforeDelete, "backspace keeps blank space");
    SendMessage(edit, WM_CHAR, 'x', 1);
    pump();
    verify(viewportPosition().y == beforeDelete, "typing keeps blank space");
    backspace();
    enter();
    verify(viewportPosition().y == beforeDelete && document() == textBeforeScroll, "enter keeps blank space");
    chooseTheme(1);
    pump();
    verify(viewportPosition().y == beforeDelete, "theme keeps blank space");
    chooseTheme(0);
    for (int i = 51; i <= 100; i++)
        enter();
    checkLast(100);
    verify(keyDown('F', false, 2) && finder.visible && GetFocus() == findInput && !drawer,
           "ctrl f opens find");
    verify(keyDown(VK_ESCAPE, false, 0) && !finder.visible && GetFocus() == edit, "esc closes find");
    auto checkView = [] {
        POINT before = scrollPosition();
        auto firstVisible = SendMessage(edit, EM_GETFIRSTVISIBLELINE, 0, 0);
        int y = lineTop(int(starts.size()) - 1);
        hideNote();
        POINT zero{};
        SendMessage(edit, EM_SETSCROLLPOS, 0, (LPARAM)&zero);
        showNote();
        pump();
        POINT after = scrollPosition();
        verify(before.x == after.x && before.y == after.y &&
                   firstVisible == SendMessage(edit, EM_GETFIRSTVISIBLELINE, 0, 0) &&
                   y == lineTop(int(starts.size()) - 1),
               "restore exact viewport");
    };
    checkView();
    snap(win, L"line100");
    auto growAtEnd = [&] {
        RECT original{};
        GetWindowRect(win, &original);
        int w = original.right - original.left, h = original.bottom - original.top;
        int y = lineTop(99);
        int first = SendMessage(edit, EM_GETFIRSTVISIBLELINE, 0, 0);
        auto resize = [&](int dx, int dy) {
            SetWindowPos(win, nullptr, 0, 0, w + dx, h + dy, SWP_NOMOVE | SWP_NOZORDER);
            pump();
            verify(lineTop(99) == y && (dx || SendMessage(edit, EM_GETFIRSTVISIBLELINE, 0, 0) == first),
                   "resize keeps anchor when bottom crosses last line");
        };
        RECT client{};
        GetClientRect(edit, &client);
        int atEnd = y + editorRowHeight() - client.bottom;
        for (int dy : {px(160), atEnd + 3, atEnd, atEnd - 3, atEnd - px(60), atEnd, atEnd + 2, px(160)})
            resize(0, dy);
        resize(px(120), px(160));
        SendMessage(edit, WM_CHAR, 'a', 1);
        pump();
        verify(abs(lineTop(99) - y) <= 2, "typing after grow at end");
        backspace();
        SetWindowPos(win, nullptr, 0, 0, w, h, SWP_NOMOVE | SWP_NOZORDER);
        pump();
    };
    growAtEnd();
    SendMessage(edit, WM_CHAR, 'x', 1);
    growAtEnd();
    int maximizedY = lineTop(99);
    ShowWindow(win, SW_MAXIMIZE);
    pump();
    verify(lineTop(99) == maximizedY, "maximize keeps line offset");
    SendMessage(edit, WM_CHAR, 'b', 1);
    pump();
    verify(abs(lineTop(99) - maximizedY) <= 2, "typing after maximize");
    backspace();
    ShowWindow(win, SW_RESTORE);
    pump();
    backspace();
    pump();
    SendMessage(edit, WM_VSCROLL, SB_PAGEUP, 0);
    checkView();
    RECT reading{};
    GetWindowRect(win, &reading);
    auto resizeReading = [&](int extra) {
        SetWindowPos(win, nullptr, 0, 0, reading.right - reading.left, reading.bottom - reading.top + extra,
                     SWP_NOMOVE | SWP_NOZORDER);
        pump();
    };
    resizeReading(px(40));
    verify(viewportPosition().y + editorRowHeight() < track(SB_VERT).range,
           "resize while reading earlier lines");
    resizeReading(0);
    verify(lineTop(99) > lineTop(98) && lineTop(98) > lineTop(97), "scrolled empty lines");
    db.wrap = false;
    applyFont();
    SendMessage(edit, EM_REPLACESEL, TRUE, (LPARAM)S(300, L'W').c_str());
    enter();
    checkLast(101);
    RECT bodyRect{};
    GetClientRect(edit, &bodyRect);
    verify(track(SB_HORZ).travel && lineTop(100) >= 0 && lineTop(100) + px(db.size) <= bodyRect.bottom,
           "line 101 above scrollbar");
    snap(win, L"last-row");
    SendMessage(edit, EM_SETSEL, starts[99], starts[99]);
    SendMessage(edit, WM_VSCROLL, SB_TOP, 0);
    auto vertical = track(SB_VERT);
    POINT thumb{(vertical.area.left + vertical.area.right) / 2, vertical.start + 1};
    verify(beginTrack(thumb), "vertical thumb");
    thumb.y = vertical.area.bottom - 1;
    dragTrack(thumb);
    ReleaseCapture();
    pump();
    auto atEnd = [&]() {
        return lineTop(100) >= 0 && lineTop(100) + px(db.size) <= bodyRect.bottom && caret == starts[99];
    };
    verify(atEnd() && lineTop(100) < editorRowHeight(), "drag reaches empty last row");
    SendMessage(edit, WM_VSCROLL, SB_PAGEUP, 0);
    POINT pointer{10, 10};
    ClientToScreen(edit, &pointer);
    for (int i = 0; i < 12; ++i) {
        SendMessage(edit, WM_MOUSEWHEEL, MAKEWPARAM(0, -WHEEL_DELTA), MAKELPARAM(pointer.x, pointer.y));
        pump();
    }
    verify(atEnd(), "wheel reaches empty last row");
    SendMessage(edit, WM_MOUSEWHEEL, MAKEWPARAM(0, -WHEEL_DELTA), MAKELPARAM(pointer.x, pointer.y));
    pump();
    verify(atEnd() && lineTop(100) < editorRowHeight(), "wheel stays on empty last row");
    db.wrap = true;
    db.size = normalSize;
    applyFont();
    layout();
    S large;
    for (int i = 0; i < 12000; i++)
        large += L"测试行 😀 0123456789\r\n";
    large += S(900, L'W');
    writeFile(db.dir / L"long.txt", large, false);
    verify(load(L"long.txt") && starts.size() == 12001 && lines(document()) == large, "long document");
    db.wrap = false;
    applyFont();
    verify(SendMessage(edit, EM_GETLINECOUNT, 0, 0) == 12001, "no-wrap");
    pump();
    snap(win, L"tracks");
    for (int axis : {SB_VERT, SB_HORZ}) {
        auto t = track(axis);
        verify(t.travel > 0, axis == SB_VERT ? "vertical track" : "horizontal track");
        POINT pt{(t.area.left + t.area.right) / 2, (t.area.top + t.area.bottom) / 2};
        verify(beginTrack(pt), "track hit");
        auto &coord = axis == SB_VERT ? pt.y : pt.x;
        coord = axis == SB_VERT ? t.area.top : t.area.left;
        dragTrack(pt);
        int initial = track(axis).start;
        coord = axis == SB_VERT ? t.area.bottom : t.area.right;
        dragTrack(pt);
        ReleaseCapture();
        verify(track(axis).start > initial, axis == SB_VERT ? "vertical drag" : "horizontal drag");
    }
    verify(SendMessage(edit, EM_GETFIRSTVISIBLELINE, 0, 0) > 11970, "long scroll position");
    SendMessage(edit, WM_MOUSEWHEEL, MAKEWPARAM(MK_SHIFT, 120), 0);
    verify(SendMessage(edit, EM_GETFIRSTVISIBLELINE, 0, 0) > 11970, "shift wheel position");
    checkView();
    db.wrap = true;
    applyFont();
    verify(SendMessage(edit, EM_GETLINECOUNT, 0, 0) > 12001, "wrap");
    verify(!track(SB_HORZ).travel, "wrapped scrollbar");
    SendMessage(edit, EM_REPLACESEL, TRUE, (LPARAM)L"测试");
    verify(dirty && save() && readFile(db.dir / db.current) == large + L"测试", "long roundtrip");
    writeFile(db.dir / L"edit.txt", L"12345\r\n67890\r\n23456", false);
    verify(load(L"edit.txt"), "editing sample");
    SetFocus(edit);
    SendMessage(edit, EM_SETSEL, 0, 12);
    verify(keyDown(VK_TAB, false, 0) && document() == L"\t12345\r\t67890\r23456", "indent excludes next row");
    verify(keyDown(VK_TAB, false, 4), "shift tab");
    verify(document() == L"12345\r67890\r23456", "unindent selected lines");
    SendMessage(edit, EM_SETSEL, 0, -1);
    indentLines(false);
    verify(document() == L"\t12345\r\t67890\r\t23456", "indent all");
    SendMessage(edit, WM_UNDO, 0, 0);
    verify(document() == L"12345\r67890\r23456", "undo block indent");
    pump();
    auto point = [](int cp) {
        auto p = charPoint(cp);
        p.y += px(3);
        return p;
    };
    for (int opacity : {100, 50}) {
        db.opacity = opacity;
        applyWindow();
        pump();
        POINT a = point(1), b = point(15);
        if (opacity == 50)
            swap(a, b);
        column.begin(a);
        SendMessage(edit, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(b.x, b.y));
        SendMessage(edit, WM_LBUTTONUP, 0, MAKELPARAM(b.x, b.y));
        pump();
        verify(column.active() && column.text() == L"23\r\n78\r\n34", "column selection");
        column.replace(L"X");
        verify(document() == L"1X45\r6X90\r2X56", "column replace");
        SendMessage(edit, WM_UNDO, 0, 0);
        verify(document() == L"12345\r67890\r23456", "undo column replace");
    }
    SendMessage(edit, EM_SETSEL, 0, -1);
    SendMessage(edit, EM_REPLACESEL, TRUE, (LPARAM)L"甲乙丙丁\r壹\r\r春夏秋冬");
    pump();
    column.begin(point(1));
    column.moveTo(point(starts[3] + 3));
    column.finish();
    verify(column.text() == L"乙丙\r\n\r\n\r\n夏秋", "column skips short and empty lines");
    column.replace(L"");
    verify(document() == L"甲丁\r壹\r\r春冬", "column delete preserves paragraphs");
    SendMessage(edit, EM_SETSEL, 0, -1);
    SendMessage(edit, EM_REPLACESEL, TRUE, (LPARAM)L"    一\r  二\r\t三\r");
    SendMessage(edit, EM_SETSEL, 0, -1);
    indentLines(true);
    verify(document() == L"一\r二\r三\r", "unindent spaces and tabs");
    SendMessage(edit, EM_SETSEL, 0, -1);
    SendMessage(edit, EM_REPLACESEL, TRUE, (LPARAM)L"QuickNote quicknote\r中文 QuickNote\r.* 中文");
    SendMessage(edit, EM_SETSEL, 0, 9);
    keyDown('F', false, 2);
    pump();
    verify(text(findInput) == L"QuickNote" && finder.matches.size() == 3 && finder.current == 0,
           "search selection");
    keyDown(VK_RETURN, false, 4);
    verify(finder.current == 2, "previous wraps");
    keyDown(VK_RETURN, false, 0);
    verify(finder.current == 0, "next wraps");
    finder.invoke(FindBar::Case);
    verify(finder.matches.size() == 2, "match case");
    keyDown('H', false, 2);
    SetWindowText(replaceInput, L"笔记");
    pump();
    snap(win, L"replace50");
    verify(GetFocus() == replaceInput && finder.expanded, "replace input");
    keyDown(VK_RETURN, false, 0);
    verify(document() == L"笔记 quicknote\r中文 QuickNote\r.* 中文" && finder.matches.size() == 1,
           "replace one");
    SetWindowText(findInput, L".*");
    verify(finder.matches.size() == 1, "literal find");
    SetWindowText(findInput, L"中文");
    SetWindowText(replaceInput, L"新内容");
    db.opacity = 100;
    applyWindow();
    pump();
    snap(win, L"replace");
    RECT fullSize{};
    GetWindowRect(win, &fullSize);
    SetWindowPos(win, nullptr, 0, 0, px(260), px(140), SWP_NOACTIVATE | SWP_NOZORDER | SWP_NOMOVE);
    pump();
    snap(win, L"findSmall");
    SetWindowPos(win, nullptr, 0, 0, fullSize.right - fullSize.left, fullSize.bottom - fullSize.top,
                 SWP_NOACTIVATE | SWP_NOZORDER | SWP_NOMOVE);
    pump();
    finder.invoke(FindBar::All);
    verify(document() == L"笔记 quicknote\r新内容 QuickNote\r.* 新内容" && finder.resultCount() == L"0/0",
           "replace all");
    SendMessage(edit, WM_UNDO, 0, 0);
    verify(document() == L"笔记 quicknote\r中文 QuickNote\r.* 中文", "single undo replace all");
    SetWindowText(replaceInput, L"");
    finder.invoke(FindBar::All);
    verify(document() == L"笔记 quicknote\r QuickNote\r.* ", "remove all");
    SetWindowText(findInput, L"no match");
    finder.invoke(FindBar::All);
    verify(document() == L"笔记 quicknote\r QuickNote\r.* " && finder.matches.empty(), "no matching text");
    keyDown(VK_ESCAPE, false, 0);
    SetWindowPos(win, nullptr, 0, 0, px(650), px(350), SWP_NOACTIVATE | SWP_NOZORDER | SWP_NOMOVE);
    SendMessage(edit, EM_SETSEL, 0, -1);
    SendMessage(edit, EM_REPLACESEL, TRUE, (LPARAM)L"cat scatter CAT\r猫cat cat2 cat_name\r(cat) cat.");
    SendMessage(edit, EM_SETSEL, 0, 3);
    int oldTop = editTop();
    keyDown('F', false, 2);
    if (finder.sensitive)
        finder.invoke(FindBar::Case);
    verify(finder.matches.size() == 8, "literal substring matches");
    finder.invoke(FindBar::Whole);
    pump();
    verify(finder.matches.size() == 4 && finder.current == 0, "whole word boundaries");
    verify(editTop() == oldTop && finder.bounds().left > px(200), "find floats at right");
    RECT panelRect = finder.bounds();
    POINT buttonPoint{panelRect.right - px(16), panelRect.top + px(20)};
    auto editorContains = [&] {
        POINT local = buttonPoint;
        MapWindowPoints(win, edit, &local, 1);
        HRGN r = CreateRectRgn(0, 0, 0, 0);
        bool inside = GetWindowRgn(edit, r) != ERROR && PtInRegion(r, local.x, local.y);
        DeleteObject(r);
        return inside;
    };
    verify(!editorContains() && findHit(hits, buttonPoint) == FindBar::Close, "floating button hit");
    int marks = 0, activeMarks = 0;
    visibleMatches([&](RECT, bool active) {
        ++marks;
        activeMarks += active;
    });
    verify(marks == 4 && activeMarks == 1, "visible highlights");
    verify(keyDown(VK_DOWN, false, 0) && finder.current == 1, "next highlighted result");
    verify(keyDown(VK_UP, false, 0) && finder.current == 0, "previous highlighted result");
    pump();
    snap(win, L"findRight");
    db.opacity = 50;
    applyWindow();
    pump();
    snap(win, L"matches50");
    db.opacity = 100;
    applyWindow();
    pump();
    finder.invoke(FindBar::Case);
    verify(finder.matches.size() == 3, "whole and case combined");
    finder.invoke(FindBar::Expand);
    SetWindowText(replaceInput, L"dog");
    pump();
    snap(win, L"replaceRight");
    finder.invoke(FindBar::All);
    verify(document() == L"dog scatter CAT\r猫cat cat2 cat_name\r(dog) dog.", "whole word replace");
    finder.close();
    pump();
    verify(editorContains(), "restore editor after find");
    SendMessage(edit, EM_SETSEL, 0, -1);
    SendMessage(edit, EM_REPLACESEL, TRUE, (LPARAM)L"1234567890 1234567890 1234567890 cat.");
    SendMessage(edit, EM_SETSEL, 33, 36);
    keyDown('F', false, 2);
    pump();
    verify(finder.current == 0 && editTop() == oldTop, "open keeps selected row in place");
    keyDown(VK_DOWN, false, 0);
    pump();
    verify(px(editTop()) >= finder.bounds().bottom, "navigation exposes covered first line match");
    finder.close();
    verify(editTop() == oldTop, "restore after covered match");
    verify(keyDown('B', false, 2) && notePopup.handle && !drawer && notePopup.recent.size() > 1,
           "recent popup");
    pump();
    snap(notePopup.handle, L"recent");
    verify(notePopup.hoverRow == 0 && notePopup.recent.front() == db.current, "recent starts on current");
    S previous = notePopup.recent[1];
    keyDown(VK_DOWN, false, 0);
    verify(notePopup.hoverRow == 1, "down selects previous");
    keyDown(VK_UP, false, 0);
    verify(notePopup.hoverRow == 0, "recent up");
    keyDown(VK_DOWN, false, 0);
    keyDown(VK_RETURN, false, 0);
    verify(db.current == previous && !notePopup.handle, "recent switch");
    keyDown('B', false, 2);
    keyDown(VK_ESCAPE, false, 0);
    verify(!notePopup.handle && db.current == previous, "recent cancel");
    openSettings();
    settingAction(navBase + Shortcuts);
    settingAction(22);
    pump();
    snap(settings, L"record");
    verify(Key{3, VK_SPACE}.valid() && record == 0, "space key valid");
    verify(findHit(options, POINT{px(180), px(319)}) == 29, "space preset hit");
    auto oldKey = db.keys[2];
    settingAction(24);
    settingAction(29);
    Store reloaded;
    reloaded.init(db.dir);
    verify(reloaded.keys[2] == Key{3, VK_SPACE}, "space shortcut persistence");
    db.keys[2] = oldKey;
    // Only exercise global registration when the shortcut is available.
    if (RegisterHotKey(win, 90, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, VK_SPACE)) {
        UnregisterHotKey(win, 90);
        auto oldShow = db.keys[0];
        settingAction(22);
        keyDown(VK_SPACE, false, 3);
        verify(hot[0] && db.keys[0] == Key{3, VK_SPACE}, "register ctrl alt space");
        UnregisterHotKey(win, hotId[0]);
        hot[0] = false;
        Store testConfig;
        testConfig.init(db.dir);
        verify(testConfig.keys[0] == Key{3, VK_SPACE}, "reload ctrl alt space");
        db.keys[0] = oldShow;
        saveConfig();
    }
    settingAction(22);
    keyDown(VK_ESCAPE, false, 0);
    dismiss();
    S many;
    for (int i = 0; i < 1500; ++i)
        many += L"ABC abc ABC    int value = 0;   return value;    // 0123456789\r";
    SendMessage(edit, EM_SETSEL, 0, -1);
    SendMessage(edit, EM_REPLACESEL, TRUE, (LPARAM)many.c_str());
    SendMessage(edit, EM_SETSEL, 0, 3);
    keyDown('F', false, 2);
    pump();
    auto countVisible = []() {
        int n = 0;
        visibleMatches([&](RECT, bool) { ++n; });
        return n;
    };
    verify(finder.matches.size() == 3000 && countVisible() > 0 && countVisible() < 100, "visible only");
    keyDown(VK_UP, false, 0);
    pump();
    verify(finder.current == 2999 && countVisible() > 0 && countVisible() < 100, "scroll to final highlight");
    auto verifyCentered = [] {
        RECT client{};
        GetClientRect(edit, &client);
        int y = charPoint(finder.matches.at(finder.current)).y;
        verify(abs(2 * y + editorRowHeight() - client.bottom) <= 4, "active match vertically centered");
    };
    verifyCentered();
    for (int k : {VK_UP, VK_UP, VK_UP, VK_DOWN, VK_DOWN}) {
        keyDown(k, false, 0);
        pump();
        verifyCentered();
    }
    snap(win, L"center");
    verify(IsWindowVisible(finder.surface), "find surface visible");
    HDC barDc = GetDC(finder.surface);
    auto sample = GetPixel(barDc, px(4), px(8));
    ReleaseDC(finder.surface, barDc);
    verify(sample == panel, "find surface opaque above editor");
    finder.invoke(FindBar::Expand);
    SetWindowText(replaceInput, L"sample");
    db.opacity = 50;
    applyWindow();
    pump();
    for (int i = 0; i < 6; i++) {
        finder.invoke(FindBar::Previous);
        pump();
        verifyCentered();
    }
    snap(win, L"findDense");
    db.opacity = 100;
    applyWindow();
    pump();
    finder.invoke(FindBar::Expand);
    pump();
    verify(document() == many, "find preserves text");
    finder.close();
    verify(countVisible() == 0, "clear on close");
    SendMessage(edit, EM_SETSEL, starts[640], starts[640] + 3);
    scrollToRow(charPoint(starts[640]).y - charPoint(0).y - editorRowHeight() * 2);
    pump();
    int beforeFind = lineTop(640);
    keyDown('F', false, 2);
    pump();
    verify(lineTop(640) == beforeFind && finder.current == 1280, "ctrl f keeps selection in place");
    keyDown(VK_DOWN, false, 0);
    pump();
    verifyCentered();
    finder.invoke(FindBar::Expand);
    SetWindowText(replaceInput, L"X");
    pump();
    int beforeAll = lineTop(640);
    finder.invoke(FindBar::All);
    verify(finder.resultCount() == L"0/0", "replace all immediate count");
    pump();
    verify(lineTop(640) == beforeAll && paragraph(finder.selection().cpMin) == 640,
           "replace all keeps viewport and caret");
    SetWindowText(findInput, L"X");
    SetWindowText(replaceInput, L"replacement that wraps onto another display line");
    db.opacity = 50;
    applyWindow();
    pump();
    int firstVisible = SendMessage(edit, EM_GETFIRSTVISIBLELINE, 0, 0);
    int firstRow = paragraph(SendMessage(edit, EM_LINEINDEX, firstVisible, 0));
    int beforeWrap = lineTop(firstRow);
    finder.invoke(FindBar::All);
    pump();
    verify(finder.resultCount() == L"0/0" && abs(lineTop(firstRow) - beforeWrap) <= 1,
           "replace all anchors first visible text across wrapping");
    snap(win, L"replaceAllStable");
    db.opacity = 100;
    applyWindow();
    finder.close();
    pump();
    S longMatch(120, L'W');
    SendMessage(edit, EM_SETSEL, 0, -1);
    SendMessage(edit, EM_REPLACESEL, TRUE, (LPARAM)longMatch.c_str());
    SendMessage(edit, EM_SETSEL, 0, -1);
    keyDown('F', false, 2);
    pump();
    verify(finder.matches.size() == 1 && countVisible() > 1, "wrapped highlight slices");
    finder.close();
    db.wrap = false;
    applyFont();
    S wide;
    for (int i = 0; i < 1000; i++)
        wide += L"ABC ";
    SendMessage(edit, EM_SETSEL, 0, -1);
    SendMessage(edit, EM_REPLACESEL, TRUE, (LPARAM)wide.c_str());
    SendMessage(edit, EM_SETSEL, 0, 3);
    keyDown('F', false, 2);
    keyDown(VK_UP, false, 0);
    pump();
    verify(finder.current == 999 && viewportPosition().x > 0 && countVisible() > 0 && countVisible() < 100,
           "horizontal highlights");
    finder.close();
    db.wrap = true;
    applyFont();
    auto gdi = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
    for (int i = 0; i < 20; i++) {
        openSettings();
        settingAction(navBase + i % TabCount);
        dismiss();
        setDrawer(true);
        notePopup.open(db.current, POINT{150, 150});
        verify(notePopup.handle != nullptr, "repeat menu");
        notePopup.close();
        setDrawer(false);
    }
    verify(GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS) <= gdi + 8, "GDI leak");
    quit();
}
