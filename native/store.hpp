#pragma once
#include <windows.h>
#include <shellapi.h>
#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>
#include <map>
#include <cwctype>
#include <stdexcept>
#include <sstream>
#include <cmath>
using namespace std;
namespace fs = std::filesystem;
using S = wstring;
using Names = vector<S>;

inline S lower(S s) {
    for (auto &c : s)
        c = towlower(c);
    return s;
}
inline S trim(S s) {
    auto i = s.find_first_not_of(L" \t\r\n");
    return i == S::npos ? L"" : s.substr(i, s.find_last_not_of(L" \t\r\n") - i + 1);
}
inline Names split(const S &s, wchar_t sep) {
    Names out;
    for (size_t i = 0;;) {
        auto j = s.find(sep, i);
        out.push_back(s.substr(i, j - i));
        if (j == S::npos)
            return out;
        i = j + 1;
    }
}
inline S join(const Names &a, const S &sep) {
    S s;
    for (auto &v : a) {
        if (!s.empty())
            s += sep;
        s += v;
    }
    return s;
}
inline S lines(const S &s) {
    S out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == L'\r') {
            if (i + 1 < s.size() && s[i + 1] == L'\n')
                i++;
            out += L"\r\n";
        } else if (s[i] == L'\n')
            out += L"\r\n";
        else
            out += s[i];
    }
    return out;
}
struct File {
    HANDLE h;
    ~File() {
        if (h != INVALID_HANDLE_VALUE)
            CloseHandle(h);
    }
};
inline S readFile(const fs::path &path) {
    File file{CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr,
                          OPEN_EXISTING, 0, nullptr)};
    LARGE_INTEGER n;
    if (!GetFileSizeEx(file.h, &n) || n.QuadPart > INT_MAX)
        throw runtime_error("read");
    string raw(size_t(n.QuadPart), 0);
    DWORD done = 0;
    if (!ReadFile(file.h, raw.data(), DWORD(raw.size()), &done, nullptr) || done != raw.size())
        throw runtime_error("read");
    int start = raw.compare(0, 3, "\xef\xbb\xbf") == 0 ? 3 : 0;
    if (int(done) == start)
        return {};
    int count =
        MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, raw.data() + start, done - start, nullptr, 0);
    if (!count || raw.find('\0') != string::npos)
        throw runtime_error("encoding");
    S result(count, 0);
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, raw.data() + start, done - start, result.data(),
                             count))
        throw runtime_error("utf8");
    return result;
}
inline void writeFile(const fs::path &path, const S &s, bool replace) {
    int n = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, s.data(), int(s.size()), nullptr, 0, nullptr,
                                nullptr);
    if (!n && !s.empty())
        throw runtime_error("encoding");
    string raw(n, 0);
    if (n && !WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, s.data(), int(s.size()), raw.data(), n,
                                  nullptr, nullptr))
        throw runtime_error("encoding");
    auto tmp = path.parent_path() /
               (L".qn-" + to_wstring(GetCurrentProcessId()) + L"-" + to_wstring(GetTickCount64()) + L".tmp");
    bool ok;
    {
        File file{
            CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr)};
        if (file.h == INVALID_HANDLE_VALUE)
            throw runtime_error("create");
        DWORD done = 0;
        ok = WriteFile(file.h, raw.data(), n, &done, nullptr) && done == raw.size() &&
             FlushFileBuffers(file.h);
    }
    if (!ok || !MoveFileExW(tmp.c_str(), path.c_str(),
                            MOVEFILE_WRITE_THROUGH | (replace ? MOVEFILE_REPLACE_EXISTING : 0))) {
        DeleteFileW(tmp.c_str());
        throw runtime_error("write");
    }
}
inline bool safeName(const S &s) {
    if (s.empty() || s.back() == L'.' || s.back() == L' ' || s.find_first_of(L"<>:\"/\\|?*") != S::npos)
        return false;
    for (auto c : s)
        if (c < 32)
            return false;
    S stem = lower(trim(s.substr(0, s.find(L'.'))));
    if (stem == L"aux" || stem == L"nul" || stem == L"con" || stem == L"prn" || stem == L"conin$" ||
        stem == L"conout$")
        return false;
    return !(stem.size() == 4 && (stem.substr(0, 3) == L"com" || stem.substr(0, 3) == L"lpt") &&
             wcschr(L"123456789¹²³", stem[3]));
}
inline int integer(const S &s, int fallback, int minimum, int maximum) {
    wchar_t *end;
    long x = wcstol(s.c_str(), &end, 10);
    return !s.empty() && !*end && x >= minimum && x <= maximum ? int(x) : fallback;
}
inline S flag(bool v) {
    return v ? L"True" : L"False";
}
const Names actions = {L"menu", L"pass", L"pin", L"settings", L"minimize", L"maximize", L"hide", L"mini"};
const int actionCount = int(actions.size());
struct Key {
    int mod, vk;
    S value() const { return to_wstring(mod) + L"," + to_wstring(vk); }
    bool operator==(Key other) const { return mod == other.mod && vk == other.vk; }
    bool valid() const {
        return (mod & 3) && ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9') ||
                             (vk >= VK_F1 && vk <= VK_F24) || vk == VK_SPACE);
    }
    void parse(S s) {
        auto a = split(s, ',');
        if (a.size() != 2)
            return;
        Key k{integer(a[0], 0, 1, 15), integer(a[1], 0, 1, 255)};
        if (k.valid())
            *this = k;
    }
    S label() const {
        S s;
        if (mod & 2)
            s += L"Ctrl+";
        if (mod & 1)
            s += L"Alt+";
        if (mod & 4)
            s += L"Shift+";
        if (mod & 8)
            s += L"Win+";
        return s + (vk == VK_SPACE ? S(L"Space")
                    : vk >= VK_F1  ? L"F" + to_wstring(vk - VK_F1 + 1)
                                   : S(1, wchar_t(vk)));
    }
};
struct Store {
    fs::path dir;
    S current, original, font = L"system:Microsoft YaHei", geometry;
    Names recent, extra, group[3];
    Key keys[3] = {{3, 'N'}, {3, 'P'}, {2, 'B'}};
    int theme = 0, size = 16, opacity = 100, passOpacity = 30;
    bool pin = true, numbers = true, autosave = true, wrap = true, overrideAlpha = true, mini = false,
         remember = true, miniSnow = true;
    void reset() {
        group[0] = {L"menu"};
        group[1] = {L"pass", L"pin", L"settings", L"hide"};
        group[2] = {L"minimize", L"maximize", L"mini"};
    }
    void parseGroups(const S &v) {
        auto sides = split(v, '|');
        if (sides.size() != 2)
            return;
        Names left = actions;
        for (int i = 0; i < 2; i++) {
            group[i].clear();
            for (auto &n : split(sides[i], ',')) {
                if (n.empty())
                    continue;
                auto it = find(left.begin(), left.end(), n);
                if (it == left.end()) {
                    reset();
                    return;
                }
                left.erase(it);
                group[i].push_back(n);
            }
        }
        group[2] = left;
    }
    void init(fs::path folder) {
        dir = folder;
        fs::create_directories(dir);
        reset();
        auto path = dir / L"QuickNote.ini";
        if (!fs::exists(path))
            return;
        auto a = split(readFile(path), L'\n');
        for (auto &s : a)
            if (!s.empty() && s.back() == L'\r')
                s.pop_back();
        if (a.size() < 9)
            throw runtime_error("config");
        current = a[0];
        keys[0].parse(a[1] + L"," + a[2]);
        theme = integer(a[3], 0, 0, 8);
        size = integer(a[4], 16, 11, 36);
        opacity = integer(a[5], 100, 0, 100);
        pin = a[6] != L"False";
        numbers = a[7] != L"False";
        autosave = a[8] != L"False";
        passOpacity = min(30, opacity);
        for (size_t i = 9; i < a.size(); i++) {
            auto &s = a[i];
            if (s.empty())
                continue;
            if (s.front() != L':') {
                if (safeName(s))
                    recent.push_back(s);
                continue;
            }
            auto pos = s.find(L'=');
            auto k = s.substr(0, pos), v = s.substr(pos + 1);
            if (k == L":font")
                font = v;
            else if (k == L":header")
                parseGroups(v);
            else if (k == L":window") {
                geometry = v;
                remember = v != L"off";
            } else if (k == L":passKey")
                keys[1].parse(v);
            else if (k == L":recentKey")
                keys[2].parse(v);
            else if (k == L":drawerKey")
                continue;
            else if (k == L":wrap")
                wrap = v != L"False";
            else if (k == L":miniSnow")
                miniSnow = v != L"False";
            else if (k == L":overrideOpacity")
                overrideAlpha = v != L"False";
            else if (k == L":passOpacity")
                passOpacity = integer(v, 30, 0, 100);
            else
                extra.push_back(s);
        }
    }
    void config() {
        S s = current + L"\r\n" + to_wstring(keys[0].mod) + L"\r\n" + to_wstring(keys[0].vk) + L"\r\n" +
              to_wstring(theme) + L"\r\n" + to_wstring(size) + L"\r\n" + to_wstring(opacity) + L"\r\n" +
              flag(pin) + L"\r\n" + flag(numbers) + L"\r\n" + flag(autosave) + L"\r\n";
        for (auto &n : recent)
            s += n + L"\r\n";
        for (auto &v : extra)
            s += v + L"\r\n";
        s += L":window=" + (remember ? geometry : L"off") + L"\r\n:recentKey=" + keys[2].value() +
             L"\r\n:passKey=" + keys[1].value() + L"\r\n:header=" + join(group[0], L",") + L"|" +
             join(group[1], L",") + L"\r\n:wrap=" + flag(wrap) + L"\r\n:font=" + font + L"\r\n:miniSnow=" +
             flag(miniSnow) + L"\r\n:overrideOpacity=" + flag(overrideAlpha) + L"\r\n:passOpacity=" +
             to_wstring(passOpacity) + L"\r\n";
        writeFile(dir / L"QuickNote.ini", s, true);
    }
    void forget(const S &name) {
        recent.erase(
            remove_if(recent.begin(), recent.end(), [&](auto &n) { return lower(name) == lower(n); }),
            recent.end());
    }
    void select(const S &name) {
        current = name;
        forget(name);
        recent.insert(recent.begin(), name);
    }
    Names list(S filter = L"") {
        filter = lower(trim(filter));
        map<S, size_t> rank;
        for (size_t i = 0; i < recent.size(); i++)
            rank.emplace(lower(recent[i]), i);
        vector<pair<pair<size_t, fs::file_time_type>, S>> entries;
        for (auto &f : fs::directory_iterator(dir)) {
            if (lower(f.path().extension().wstring()) != L".txt" || !f.is_regular_file() || f.is_symlink())
                continue;
            S n = f.path().filename().wstring(), k = lower(n);
            if (!filter.empty() && k.find(filter) == S::npos) {
                try {
                    if (lower(readFile(f.path())).find(filter) == S::npos)
                        continue;
                } catch (...) {
                    continue;
                }
            }
            entries.push_back({{rank.count(k) ? rank[k] : recent.size(), f.last_write_time()}, n});
        }
        sort(entries.begin(), entries.end(), [](auto &a, auto &b) {
            if (a.first.first != b.first.first)
                return a.first.first < b.first.first;
            if (a.first.second != b.first.second)
                return a.first.second > b.first.second;
            return a.second < b.second;
        });
        Names result;
        for (auto &item : entries)
            result.push_back(item.second);
        return result;
    }
    S unique(S base) {
        for (int i = 1;; i++) {
            auto suffix = i == 1 ? S() : L" " + to_wstring(i);
            if (base == L"未命名" && i > 1) {
                // Reserve numbers already used by older, space-separated names.
                if (fs::exists(dir / (base + suffix + L".txt")))
                    continue;
                suffix = to_wstring(i);
            }
            auto n = base + suffix + L".txt";
            if (!fs::exists(dir / n))
                return n;
        }
    }
    bool persist(const S &text) {
        bool conflict = !fs::exists(dir / current) || readFile(dir / current) != original;
        auto file = conflict ? unique(L"恢复-" + to_wstring(GetTickCount64())) : current;
        writeFile(dir / file, text, !conflict);
        if (conflict)
            select(file);
        original = text;
        return conflict;
    }
};
