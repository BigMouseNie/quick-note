#pragma once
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
    clickSettings(260, 130);
    verify(appearanceList.id == 10, "font dropdown");
    snap(settings, L"font-list");
    clickSettings(260, 130);
    verify(!appearanceList.id, "font collapse");
    clickSettings(260, 130);
    int oldFont = chosen;
    keyDown(VK_END, false);
    keyDown(VK_RETURN, false);
    verify(chosen == int(fonts.size()) - 1 && !appearanceList.id, "keyboard select");
    clickSettings(260, 130);
    appearanceList.select(oldFont);
    clickSettings(450, 94);
    keyDown(VK_ESCAPE, false);
    verify(settings && !appearanceList.id && db.theme == 1, "dropdown escape");
    clickSettings(450, 94);
    clickSettings(157, 92);
    verify(!appearanceList.id, "outside click");
    chooseTheme(0);
    for (int i = 0; i < 6; i++) {
        settingPage = i;
        pump();
        snap(settings, L"settings" + to_wstring(i));
    }
    settingPage = 4;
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
    verify(db.mini && hits.empty(), "enter mini with snowflake");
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
    settingPage = 4;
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
    enter();
    checkLast(13);
    verify(lineTop(12) - lineTop(11) > px(2 * db.size), "wrap before empty line");
    for (int i = 14; i <= 100; i++)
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
    SendMessage(edit, WM_VSCROLL, SB_PAGEUP, 0);
    checkView();
    verify(lineTop(99) > lineTop(98) && lineTop(98) > lineTop(97), "scrolled empty lines");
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
    verify(document() == L"笔记 quicknote\r新内容 QuickNote\r.* 新内容" && finder.replaced == 2,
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
    snap(win, L"findRight");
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
    verify(finder.current == 0 && px(editTop()) >= finder.bounds().bottom, "expose covered first line match");
    finder.close();
    verify(editTop() == oldTop, "restore after covered match");
    auto gdi = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
    for (int i = 0; i < 20; i++) {
        openSettings();
        settingAction(1 + i % 6);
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
