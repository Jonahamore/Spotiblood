#pragma once
#define NOMINMAX
#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0A00
#include <winsock2.h>
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <propkey.h>
#include <propvarutil.h>
#include <d2d1.h>
#include <dwrite.h>
#include <dwmapi.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mmsystem.h>
#include <winhttp.h>
#include <bcrypt.h>
#include <wincrypt.h>
#include <commdlg.h>
#include <psapi.h>
#include <array>
#include <sstream>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <functional>
#include <deque>
#include <map>
#include <set>
#include <random>
#include <filesystem>
#include <fstream>
#include <atomic>
#include <algorithm>
#include "vendor/json.hpp"
using namespace std;
namespace fs = std::filesystem;
using Microsoft::WRL::ComPtr;
using J = nlohmann::json;
using W = wstring;
using S = string;
using Task = function<void()>;
HWND wnd, edit;
fs::path root;
bool testing = false;
W wide(const S &s) {
    if (s.empty())
        return {};
    W r(MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0), 0);
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), r.data(), (int)r.size());
    return r;
}
S utf(const W &s) {
    if (s.empty())
        return {};
    S r(WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0, nullptr, nullptr), 0);
    WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), r.data(), (int)r.size(), nullptr, nullptr);
    return r;
}
W lower(W s) {
    CharLowerBuffW(s.data(), (DWORD)s.size());
    return s;
}
W tmstr(int ms) {
    ms = max(0, ms) / 1000;
    return to_wstring(ms / 60) + L":" + (ms % 60 < 10 ? L"0" : L"") + to_wstring(ms % 60);
}
void refresh() {
    if (wnd)
        InvalidateRect(wnd, nullptr, FALSE);
}
W note;
ULONGLONG until = 0;
void tell(W s) {
    note = s;
    until = GetTickCount64() + 4300;
    refresh();
}
void post(Task f) {
    auto p = new Task(move(f));
    if (!PostMessageW(wnd, WM_APP + 1, 0, (LPARAM)p))
        delete p;
}
void complain(W s) {
    post([s] { tell(s); });
}
void check(HRESULT hr) {
    if (FAILED(hr))
        throw W(L"Сбой Windows · ") + to_wstring((unsigned)hr);
}
struct Worker {
    mutex m;
    condition_variable cv;
    deque<Task> jobs;
    bool started = false;
    void push(Task f) {
        lock_guard guard(m);
        jobs.push_back(move(f));
        if (!started) {
            started = true;
            thread([this] {
                CoInitializeEx(nullptr, COINIT_MULTITHREADED);
                for (;;) {
                    Task job;
                    {
                        unique_lock lock(m);
                        cv.wait(lock, [this] { return !jobs.empty(); });
                        job = move(jobs.front());
                        jobs.pop_front();
                    }
                    try {
                        job();
                    } catch (W s) {
                        complain(s);
                    } catch (...) {
                        complain(L"Не удалось обработать данные");
                    }
                }
            }).detach();
        }
        cv.notify_one();
    }
};
Worker &disk = *new Worker, &web = *new Worker, &images = *new Worker, &storage = *new Worker;
S readFile(fs::path path) {
    ifstream f(path, ios::binary);
    if (!f)
        return {};
    return S(istreambuf_iterator<char>(f), {});
}
void writeFile(fs::path path, const S &s) {
    auto tmp = path;
    tmp += L".tmp";
    {
        ofstream f(tmp, ios::binary);
        f.write(s.data(), s.size());
        f.close();
        if (!f)
            throw W(L"Не удалось записать файл");
    }
    if (!MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        throw W(L"Не удалось сохранить данные");
}
J loadJson(fs::path path) {
    auto a = J::parse(readFile(path), nullptr, false);
    return a.is_discarded() ? J() : a;
}
void browse(W url) {
    if ((INT_PTR)ShellExecuteW(wnd, L"open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL) <= 32)
        tell(L"Не удалось открыть браузер");
}
void copyText(W s) {
    if (!OpenClipboard(wnd))
        return;
    auto n = (s.size() + 1) * 2;
    auto h = GlobalAlloc(GMEM_MOVEABLE, n);
    if (h) {
        if (auto p = GlobalLock(h)) {
            memcpy(p, s.c_str(), n);
            GlobalUnlock(h);
            EmptyClipboard();
            if (!SetClipboardData(CF_UNICODETEXT, h))
                GlobalFree(h);
        } else
            GlobalFree(h);
    }
    CloseClipboard();
}
struct Item {
    W id, name, by, album, pic;
    int ms = 0;
    bool cloud() const { return id.starts_with(L"spotify:"); }
    bool song() const {
        return (!cloud() && id != L"group-album" && id != L"group-artist" && id != L"list") ||
               id.starts_with(L"spotify:track:") || id.starts_with(L"spotify:episode:");
    }
    W url() const {
        W s = id.substr(8);
        replace(s.begin(), s.end(), L':', L'/');
        return L"https://open.spotify.com/" + s;
    }
};
using List = vector<Item>;
void to_json(J &j, const Item &t) {
    j = J::array({utf(t.id), utf(t.name), utf(t.by), utf(t.album), utf(t.pic), t.ms});
}
void from_json(const J &j, Item &t) {
    t = {wide(j.at(0)), wide(j.at(1)), wide(j.at(2)), wide(j.at(3)), wide(j.at(4)), j.at(5)};
}
void uniqueAdd(List &v, Item t) {
    if (!t.id.empty() && none_of(v.begin(), v.end(), [&](auto &a) { return a.id == t.id; }))
        v.push_back(t);
}
W prop(IPropertyStore *p, REFPROPERTYKEY k) {
    PROPVARIANT v{};
    W s;
    if (SUCCEEDED(p->GetValue(k, &v))) {
        PWSTR a = nullptr;
        if (SUCCEEDED(PropVariantToStringAlloc(v, &a))) {
            s = a;
            CoTaskMemFree(a);
        }
    }
    PropVariantClear(&v);
    return s;
}
bool playable(fs::path p) {
    static set<W> exts = {L".mp3", L".m4a", L".aac", L".wav", L".flac", L".wma"};
    return exts.count(lower(p.extension().wstring()));
}
Item localItem(fs::path p) {
    Item t{p.wstring(), p.stem().wstring(), L"На компьютере", p.parent_path().filename().wstring(),
           p.wstring()};
    ComPtr<IPropertyStore> ps;
    if (SUCCEEDED(SHGetPropertyStoreFromParsingName(p.c_str(), nullptr, GPS_BESTEFFORT, IID_PPV_ARGS(&ps)))) {
        auto a = prop(ps.Get(), PKEY_Title), b = prop(ps.Get(), PKEY_Music_Artist),
             c = prop(ps.Get(), PKEY_Music_AlbumTitle);
        if (!a.empty())
            t.name = a;
        if (!b.empty())
            t.by = b;
        if (!c.empty())
            t.album = c;
        PROPVARIANT val{};
        ps->GetValue(PKEY_Media_Duration, &val);
        if (val.vt == VT_UI8)
            t.ms = (int)(val.uhVal.QuadPart / 10000);
        PropVariantClear(&val);
    }
    return t;
}
// Adapted from app/bloodify/model/queue.blood. User requests precede context.
struct Line {
    struct Entry {
        Item t;
        int at = -1;
    };
    deque<Entry> mine, rest, past;
    List context;
    Entry now;
    bool shuffled = false;
    int repeat = 0;
    mt19937 engine{random_device{}()};
    void leave() {
        if (!now.t.id.empty()) {
            if (past.size() >= 200)
                past.pop_front();
            past.push_back(now);
        }
    }
    void deal(bool again = false) {
        int at = now.at;
        if (at < 0)
            for (auto i = past.rbegin(); i != past.rend(); ++i)
                if (i->at >= 0) {
                    at = i->at;
                    break;
                }
        rest.clear();
        for (int i = 0; i < (int)context.size(); ++i)
            if (again || (shuffled ? i != at : i > at))
                rest.push_back({context[i], i});
        if (shuffled) {
            shuffle(rest.begin(), rest.end(), engine);
            if (again && rest.size() > 1 && rest.front().t.id == now.t.id)
                swap(rest.front(), rest.back());
        }
    }
    void start(List v, int i) {
        leave();
        for (auto &e : past)
            e.at = -1;
        context = move(v);
        now = {context.at(i), i};
        deal();
    }
    bool next(bool asked) {
        if (!asked && repeat == 2)
            return true;
        if (mine.empty() && rest.empty() && repeat)
            deal(true);
        auto &d = mine.empty() ? rest : mine;
        if (d.empty())
            return false;
        leave();
        now = d.front();
        d.pop_front();
        return true;
    }
    bool back() {
        if (!shuffled && now.at > 0) {
            rest.push_front(now);
            int i = now.at - 1;
            if (!past.empty() && past.back().at == i)
                past.pop_back();
            now = {context[i], i};
            return true;
        }
        if (past.empty())
            return false;
        (now.at < 0 ? mine : rest).push_front(now);
        now = past.back();
        past.pop_back();
        return true;
    }
    void jump(int n) {
        if (n >= (int)mine.size()) {
            n -= (int)mine.size();
            mine.clear();
            while (n-- > 0 && !rest.empty())
                rest.pop_front();
        } else
            while (n-- > 0)
                mine.pop_front();
        next(true);
    }
    List rows() const {
        List v;
        for (auto *d : {&mine, &rest})
            for (auto &e : *d)
                v.push_back(e.t);
        return v;
    }
    void change(int i, int dir) {
        int k = (int)mine.size();
        auto &d = i < k ? mine : rest;
        if (i >= k)
            i -= k;
        if (i < 0 || i >= (int)d.size())
            return;
        if (!dir)
            d.erase(d.begin() + i);
        else if (i + dir >= 0 && i + dir < (int)d.size())
            swap(d[i], d[i + dir]);
        else if (dir < 0 && &d == &rest) {
            mine.push_back(d.front());
            d.pop_front();
        }
    }
} line;
