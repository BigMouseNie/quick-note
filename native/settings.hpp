#pragma once
#include "navigation.hpp"
int dragAction = -1, dragSide = -1, dragAt = -1, sliding = -1;
POINT pointer{}, grabPoint{};
RECT dragIcon{}, dragLabel{};
bool fromPreview = false;
void startLayoutDrag(int hit, POINT pt) {
    for (const auto &item : options) {
        if (item.id != hit || !PtInRect(&item.r, pt))
            continue;
        focusAction = dragAction = hit - 100;
        grabPoint = pt;
        fromPreview = item.r.top < px(110);
        dragIcon = item.r;
        dragLabel = item.r;
        if (fromPreview) {
            int mid = (item.r.left + item.r.right) / 2;
            dragLabel = {mid - px(26), item.r.bottom - px(3), mid + px(26), item.r.bottom + px(17)};
        } else {
            int y = dip(item.r.top) - 2;
            dragIcon.top = px(y + 3);
            dragIcon.bottom = px(y + 25);
            dragLabel.top = px(y + 23);
            dragLabel.bottom = px(y + 43);
        }
        return;
    }
}
RECT followPointer(RECT r) {
    OffsetRect(&r, pointer.x - grabPoint.x, pointer.y - grabPoint.y);
    return r;
}
bool startupDisabled = false;
S command() {
    return L"\"" + executable + L"\" --startup";
}
void setStartup(bool enabled) {
    if (testing || diag)
        return;
    HKEY key = nullptr;
    LONG result = RegOpenKeyEx(HKEY_CURRENT_USER, runKey, 0, KEY_SET_VALUE, &key);
    if (result == ERROR_SUCCESS) {
        auto cmd = command();
        result =
            enabled ? RegSetValueEx(key, runName, 0, REG_SZ, (BYTE *)cmd.c_str(), DWORD((cmd.size() + 1) * 2))
                    : RegDeleteValue(key, runName);
        RegCloseKey(key);
    }
    if (result != ERROR_SUCCESS)
        warn(L"无法更改启动项。");
}
void checkStartup(bool repair = false) {
    if (testing || diag)
        return;
    wchar_t buffer[2048]{};
    DWORD n = sizeof(buffer);
    regCmd =
        RegGetValue(HKEY_CURRENT_USER, runKey, runName, RRF_RT_REG_SZ, nullptr, buffer, &n) == ERROR_SUCCESS
            ? buffer
            : L"";
    BYTE data[32]{};
    n = sizeof(data);
    startupDisabled =
        RegGetValue(HKEY_CURRENT_USER,
                    L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run", runName,
                    RRF_RT_REG_BINARY, nullptr, data, &n) == ERROR_SUCCESS &&
        n >= 4 && (data[0] == 3 || data[0] == 7);
    if (repair && regCmd.size() > 16 && regCmd[0] == '"' &&
        regCmd.substr(regCmd.size() - 11) == L"\" --startup") {
        auto old = regCmd.substr(1, regCmd.size() - 12);
        auto drive = old.substr(0, 3);
        if (lower(fs::path(old).extension().wstring()) == L".exe" &&
            GetDriveType(drive.c_str()) == DRIVE_FIXED &&
            GetFileAttributes(old.c_str()) == INVALID_FILE_ATTRIBUTES) {
            auto err = GetLastError();
            if (err == ERROR_PATH_NOT_FOUND || err == ERROR_FILE_NOT_FOUND)
                setStartup(true);
        }
    }
}
void slideValue(int id, int x) {
    if (id == 14 && !db.overrideAlpha)
        return;
    int value = clamp(x - 242, 0, 194);
    if (id == 12) {
        db.size = 11 + MulDiv(value, 25, 194);
        applyFont();
    } else {
        if (id == 13)
            db.opacity = MulDiv(value, 100, 194);
        else
            db.passOpacity = MulDiv(value, 100, 194);
        applyWindow();
    }
    invalidate(settings);
    layout();
    SetTimer(win, Prefs, 450, nullptr);
}
#include "dropdown.hpp"
void placeAction(Names *groups, int which, int side, int slot) {
    auto name = actions[which];
    for (int i = 0; i < 3; i++) {
        auto &g = groups[i];
        auto it = find(g.begin(), g.end(), name);
        if (it != g.end()) {
            if (side == i && it - g.begin() < slot)
                slot--;
            g.erase(it);
        }
    }
    auto &target = groups[side];
    target.insert(target.begin() + clamp(slot, 0, int(target.size())), name);
}
void drawSettings(HDC dc) {
    options.clear();
    auto txt = [&](S s, int y, int x = 114, int right = 493) { label(dc, s, box(x, y, right, y + 26), ink); };
    auto tip = [&](S s, int y) { label(dc, s, box(114, y, 496, y + 23), muted, smallFont); };
    auto btn = [&](int id, S s, int x, int y, int w, bool active = true) {
        button(dc, options, id, box(x, y, x + w, y + 28), s, active);
    };
    auto toggle = [&](int id, S title, int y, bool enabled) {
        constexpr int left = 114, right = 493;
        txt(title, y, left, right - 40);
        RECT r = box(left, y, right, y + 29);
        options.push_back({id, r, L""});
        fill(dc, box(right - 38, y + 5, right, y + 25), enabled ? accent : muted, 10);
        int x = right - (enabled ? 17 : 35);
        fill(dc, box(x, y + 8, x + 14, y + 22), enabled ? onAccent : bg, 7);
    };
    auto bar = [&](int id, S title, int y, int value, bool enabled = true) {
        int gray = (GetGValue(muted) + GetGValue(rule)) / 2;
        auto color = enabled ? accent : RGB(gray, gray, gray);
        auto textColor = enabled ? ink : muted;
        label(dc, title, box(114, y, 240, y + 26), textColor);
        int x = 242 + MulDiv(id == 12 ? value - 11 : value, 194, id == 12 ? 25 : 100);
        fill(dc, box(242, y + 12, 436, y + 16), rule, 2);
        fill(dc, box(242, y + 12, x, y + 16), color, 2);
        fill(dc, box(x - 7, y + 7, x + 7, y + 21), color, 7);
        fill(dc, box(x - 4, y + 10, x + 4, y + 18), bg, 4);
        label(dc, to_wstring(value) + (id == 12 ? L" px" : L"%"), box(440, y, 493, y + 27), textColor,
              smallFont, DT_RIGHT);
        if (enabled)
            options.push_back({id, box(234, y, 444, y + 29), L""});
    };
    drawFrame(dc, settings);
    fill(dc, box(5, 38, 505, 39), rule);
    label(dc, L"设置", box(16, 3, 250, 36), ink, titleFont);
    button(dc, options, 0, box(469, 5, 503, 34), L"\uE8BB", false, icons);
    drawNavigation(dc);
    label(dc, headings[settingPage], box(114, 46, 360, 75), ink, boldFont);
    switch (settingPage) {
    case Appearance:
        txt(L"界面风格", 80);
        appearanceList.trigger(dc, 9, themes[db.theme]);
        txt(L"正文字体", 118);
        appearanceList.trigger(dc, 10, fonts[chosen].title);
        btn(11, L"导入字体", 405, 118, 87);
        bar(12, L"字体大小", 156, db.size);
        bar(13, L"背景不透明度", 192, db.opacity);
        fill(dc, box(114, 228, 493, 282), panel, 7);
        label(dc, L"随手记下一个想法。 Aa 123", box(126, 229, 481, 281), ink, body);
        toggle(15, L"显示行号", 293, db.numbers);
        toggle(16, L"自动换行", 327, db.wrap);
        appearanceList.draw(dc);
        break;
    case Modes:
        toggle(19, L"默认置顶", 77, db.pin);
        toggle(26, L"记住窗口状态", 111, db.remember);
        fill(dc, box(114, 151, 493, 152), rule);
        label(dc, L"极简模式", box(114, 158, 493, 184), ink, boldFont);
        toggle(20, L"启用极简模式", 185, db.mini);
        toggle(30, L"左上角显示雪花按钮", 219, db.miniSnow);
        fill(dc, box(114, 259, 493, 260), rule);
        label(dc, L"鼠标穿透", box(114, 266, 493, 292), ink, boldFont);
        toggle(21, L"穿透时调整背景不透明度", 293, db.overrideAlpha);
        bar(14, L"穿透不透明度", 327, db.passOpacity, db.overrideAlpha);
        break;
    case Shortcuts:
        for (int i = 0; i < 3; i++) {
            int y = 80 + i * 48 + (i == 2 ? 54 : 0);
            txt(i == 0 ? L"呼出 / 隐藏笔记" : i == 1 ? L"切换鼠标穿透" : L"切换最近笔记", y);
            btn(22 + i,
                record == i ? L"按新组合键 · Esc 取消"
                            : ((i < 2 && !hot[i] ? L"未注册 · " : L"") + db.keys[i].label()),
                308, y, 184);
        }
        fill(dc, box(114, 175, 493, 176), rule);
        label(dc, L"笔记窗口内", box(114, 189, 400, 218), ink, boldFont);
        if (record >= 0)
            btn(29, L"使用 Ctrl + Alt + Space", 114, 306, 202);
        break;
    case LayoutPrefs: {
        btn(25, L"恢复默认", 398, 45, 94);
        fill(dc, box(114, 79, 493, 110), panel, 5);
        Names preview[3];
        Names *layoutGroups = db.group;
        if (dragAction >= 0 && dragSide >= 0) {
            copy_n(db.group, 3, preview);
            placeAction(preview, dragAction, dragSide, dragAt);
            layoutGroups = preview;
        }
        int x = 119;
        for (int i = 0; i < 3; i++) {
            int y = 129 + i * 70;
            tip(i == 0 ? L"左侧" : i == 1 ? L"右侧" : L"隐藏", y - 21);
            fill(dc, box(114, y, 493, y + 46), panel, 5);
            if (layoutGroups[i].empty())
                label(dc, L"拖到这里", box(114, y, 493, y + 46), muted, smallFont, DT_CENTER);
            if (i == 1)
                x = 489 - 26 * int(layoutGroups[1].size());
            int j = 0, step = layoutGroups[i].size() > 7 ? 46 : 52;
            for (auto &a : layoutGroups[i]) {
                int n = action(a), l = 118 + step * j++;
                if (i < 2) {
                    if (dragAction < 0)
                        button(dc, options, 100 + n, box(x, 80, x + 26, 108), S(1, glyphs[n]), false, icons);
                    else if (!fromPreview || dragAction != n)
                        titleIcon(dc, n, box(x, 80, x + 26, 108), n == dragAction ? accent : ink, glyphs[n]);
                    x += 26;
                }
                if (dragAction == n) {
                    if (dragSide == i)
                        fill(dc, box(l + 12, y + 44, l + 40, y + 46), accent, 1);
                    continue;
                }
                if (dragAction < 0)
                    button(dc, options, 100 + n, box(l, y + 2, l + step, y + 44), L"", focusAction == n);
                titleIcon(dc, n, box(l, y + 3, l + step, y + 25), ink, glyphs[n]);
                label(dc,
                      step < 52 && n == 7   ? L"极简"
                      : step < 52 && n == 0 ? L"笔记"
                                            : labels[n],
                      box(l, y + 23, l + step, y + 43), ink, smallFont, DT_CENTER);
            }
            if (i == 0)
                label(dc, L"文件名", box(x + 3, 80, x + 65, 109), muted, smallFont);
        }
        if (dragAction >= 0) {
            titleIcon(dc, dragAction, followPointer(dragIcon), accent, glyphs[dragAction]);
            label(dc, labels[dragAction], followPointer(dragLabel), accent, smallFont, DT_CENTER);
        }
        break;
    }
    case OtherPrefs:
        toggle(17, L"自动保存", 80, db.autosave);
        fill(dc, box(114, 122, 493, 123), rule);
        label(dc, db.dir.wstring(), box(114, 136, 380, 164), muted, smallFont);
        btn(18, L"打开目录 ↗", 384, 136, 109);
        fill(dc, box(114, 178, 493, 179), rule);
        txt(L"登录 Windows 时启动", 192);
        btn(27, regCmd.empty() ? L"启用自启动" : L"移除自启动", 383, 192, 110);
        if (!regCmd.empty() && lower(regCmd) != lower(command())) {
            tip(L"启动项指向其他位置", 232);
            btn(28, L"改用当前路径", 359, 230, 134);
        }
        if (startupDisabled && !regCmd.empty())
            tip(L"系统已禁用，请在任务管理器中启用。", 270);
        break;
    }
}
void dismiss() {
    if (!settings)
        return;
    appearanceList.close();
    HWND old = settings;
    settings = nullptr;
    EnableWindow(win, TRUE);
    DestroyWindow(old);
    settingsEdges = {};
    record = dragAction = sliding = focusAction = -1;
    SetActiveWindow(win);
    SetFocus(edit);
    paint();
    saveConfig();
}
void importFont() {
    wchar_t file[1024]{};
    OPENFILENAME of{};
    of.lStructSize = sizeof(of);
    of.hwndOwner = settings;
    of.lpstrFilter = L"字体文件\0*.ttf;*.otf\0\0";
    of.lpstrFile = file;
    of.nMaxFile = 1024;
    of.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
    if (!GetOpenFileName(&of))
        return;
    fs::path src = file, dst = db.dir / L"Fonts" / src.filename();
    if (lower(src.extension().wstring()) != L".ttf" && lower(src.extension().wstring()) != L".otf")
        return;
    fs::create_directories(dst.parent_path());
    if (fs::exists(dst)) {
        warn(L"同名字体已存在，请在字体列表中选择或换名后导入。");
        return;
    }
    fs::copy_file(src, dst);
    if (!addFont(dst)) {
        fs::remove(dst);
        warn(L"字体加载失败。");
        return;
    }
    chosen = int(fonts.size()) - 1;
    db.font = fonts[chosen].key;
    applyFont();
    layout();
}
void chooseTheme(int index) {
    POINT view = viewportPosition();
    db.theme = index;
    palette();
    // A palette change must not reflow paragraphs or reset scrollbars.
    SendMessage(edit, EM_SETBKGNDCOLOR, 0, bg);
    CHARFORMAT2W color{};
    color.cbSize = sizeof(color);
    color.dwMask = CFM_COLOR;
    color.crTextColor = ink;
    applyTextFormat(color);
    restoreViewport(view);
    invalidate(field);
    paint();
    syncOverlay();
    invalidate(settings);
}
void recordKey(Key k);
void settingAction(int id) {
    if (id == 29 && record >= 0) {
        recordKey({MOD_CONTROL | MOD_ALT, VK_SPACE});
        return;
    }
    if (id != 9 && id != 10)
        appearanceList.close();
    record = -1;
    if (id >= navBase && id < navBase + TabCount) {
        settingPage = id - navBase;
        checkStartup();
        invalidate(settings);
        return;
    }
    if (id == 0) {
        dismiss();
        return;
    }
    if (id == 9 || id == 10) {
        appearanceList.toggle(id);
        return;
    }
    if (id == 11)
        importFont();
    if (id == 15)
        db.numbers = !db.numbers;
    if (id == 16) {
        db.wrap = !db.wrap;
        applyFont();
    }
    if (id == 17) {
        db.autosave = !db.autosave;
        KillTimer(win, Autosave);
        if (dirty && db.autosave)
            SetTimer(win, Autosave, 450, nullptr);
    }
    if (id == 18)
        ShellExecute(settings, L"open", db.dir.c_str(), nullptr, nullptr, SW_NORMAL);
    if (id == 19) {
        db.pin = !db.pin;
        applyWindow();
    }
    if (id == 20) {
        dismiss();
        mini();
        return;
    }
    if (id == 30)
        db.miniSnow = !db.miniSnow;
    if (id == 21)
        db.overrideAlpha = !db.overrideAlpha;
    if (id >= 22 && id <= 24)
        record = id - 22;
    if (id == 25)
        db.reset();
    if (id == 26)
        db.remember = !db.remember;
    if (id == 27 || id == 28) {
        setStartup(id == 28 || regCmd.empty());
        checkStartup();
    }
    layout();
    invalidate(settings);
    SetTimer(win, Prefs, 80, nullptr);
}
void dropTarget(POINT pt) {
    pointer = pt;
    dragSide = -1;
    int x = dip(pt.x), y = dip(pt.y);
    if (x >= 114 && x < 494) {
        if (y >= 78 && y <= 110) {
            dragSide = x < 300 ? 0 : 1;
            int start = dragSide ? 489 - 26 * int(db.group[1].size()) : 119;
            dragAt = (x - start + 13) / 26;
        } else
            for (int i = 0; i < 3; i++)
                if (y >= 126 + i * 70 && y <= 178 + i * 70) {
                    dragSide = i;
                    int step = db.group[i].size() > 7 ? 46 : 52;
                    dragAt = (x - 118 + step / 2) / step;
                }
    }
    if (dragSide >= 0)
        dragAt = clamp(dragAt, 0, int(db.group[dragSide].size()));
    invalidate(settings);
}
void moveAction(int which, int side, int slot) {
    placeAction(db.group, which, side, slot);
    saveConfig();
    paint();
    invalidate(settings);
}
void recordKey(Key k) {
    if (k.vk == VK_ESCAPE) {
        record = -1;
        invalidate(settings);
        return;
    }
    if (!k.valid())
        return;
    int which = record;
    record = -1;
    for (int i = 0; i < 3; i++)
        if (i != which && db.keys[i] == k) {
            warn(L"快捷键重复，请换一个组合。");
            invalidate(settings);
            return;
        }
    if (k.mod == 2 && wcschr(L"ACFHNSVXYZ", k.vk))
        warn(L"此组合已用于编辑或笔记操作。");
    else if (which == 2)
        db.keys[2] = k;
    else
        updateHot(which, k);
    invalidate(settings);
    saveConfig();
    paint();
}
