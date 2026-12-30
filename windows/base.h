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
#include <d2d1.h>
#include <dwrite.h>
#include <dwmapi.h>
#include <wincodec.h>
#include <wrl/client.h>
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
Worker &web = *new Worker, &images = *new Worker;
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
    bool song() const { return id.starts_with(L"spotify:track:") || id.starts_with(L"spotify:episode:"); }
    W url() const {
        W s = id.substr(8);
        replace(s.begin(), s.end(), L':', L'/');
        return L"https://open.spotify.com/" + s;
    }
};
using List = vector<Item>;
void uniqueAdd(List &v, Item t) {
    if (!t.id.empty() && none_of(v.begin(), v.end(), [&](auto &a) { return a.id == t.id; }))
        v.push_back(t);
}
atomic<int> positionMs = 0, lengthMs = 0;
