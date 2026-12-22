#pragma once
bool addFont(const fs::path &path) {
    if (!AddFontResourceEx(path.c_str(), FR_PRIVATE, nullptr))
        return false;
    WCHAR name[LF_FACESIZE]{};
    {
        Gdiplus::PrivateFontCollection collection;
        Gdiplus::FontFamily family;
        int n = 0;
        if (collection.AddFontFile(path.c_str()) == Gdiplus::Ok &&
            collection.GetFamilies(1, &family, &n) == Gdiplus::Ok && n)
            family.GetFamilyName(name);
    }
    if (!name[0]) {
        RemoveFontResourceEx(path.c_str(), FR_PRIVATE, nullptr);
        return false;
    }
    fonts.push_back({L"file:" + path.filename().wstring(), name, S(name) + L" · 导入"});
    return true;
}
void initFonts() {
    fonts = {{L"system:Microsoft YaHei", L"Microsoft YaHei", L"微软雅黑"}};
    for (auto f :
         vector<Face>{{L"system:SimSun", L"SimSun", L"宋体"}, {L"system:FangSong", L"FangSong", L"仿宋"}})
        if (available(f.name))
            fonts.push_back(f);
    int n = 0;
    for (S name : {L"Consolas", L"Cascadia Code", L"Cascadia Mono", L"Courier New", L"Lucida Console"})
        if (n < 3 && available(name)) {
            fonts.push_back({L"system:" + name, name, name});
            ++n;
        }
    auto folder = db.dir / L"Fonts";
    if (fs::exists(folder))
        for (auto &f : fs::directory_iterator(folder)) {
            auto ext = lower(f.path().extension().wstring());
            if (ext == L".ttf" || ext == L".otf")
                addFont(f.path());
        }
    for (size_t i = 0; i < fonts.size(); i++)
        if (db.font == fonts[i].key)
            chosen = int(i);
}
void applyTextFormat(CHARFORMAT2W &format) {
    SendMessage(edit, EM_SETCHARFORMAT, SCF_ALL, (LPARAM)&format);
    SendMessage(edit, EM_SETCHARFORMAT, SCF_DEFAULT, (LPARAM)&format);
}
void applyFont() {
    int size = min(db.size, clamp(db.size - 2, 14, 24));
    auto numbers = font(L"Segoe UI", size);
    if (numbers) {
        DeleteObject(numberFont);
        numberFont = numbers;
        HDC dc = GetDC(edit);
        auto old = SelectObject(dc, numberFont);
        SIZE extent{};
        GetTextExtentPoint32(dc, L"8", 1, &extent);
        digitWidth = max(1, dip(extent.cx) + 1);
        SelectObject(dc, old);
        ReleaseDC(edit, dc);
    }
    auto next = font(fonts[chosen].name, db.size);
    SendMessage(edit, WM_SETFONT, (WPARAM)next, TRUE);
    DeleteObject(body);
    body = next;
    SendMessage(edit, EM_SETBKGNDCOLOR, 0, bg);
    CHARFORMAT2W format{};
    format.cbSize = sizeof(format);
    format.dwMask = CFM_FACE | CFM_SIZE | CFM_COLOR;
    format.crTextColor = ink;
    format.yHeight = db.size * 15;
    lstrcpyn(format.szFaceName, fonts[chosen].name.c_str(), LF_FACESIZE);
    applyTextFormat(format);
    SendMessage(edit, EM_SETTARGETDEVICE, 0, db.wrap ? 0 : 1);
    SendMessage(edit, EM_SHOWSCROLLBAR, SB_HORZ, !db.wrap);
    invalidate(field);
    paint();
}
