#pragma once
// The SDK runs in a private browser profile. Only the native OAuth worker ever
// touches a refresh token. The loopback listener is scoped to a single launch.
#include <memory>
#include <sstream>
struct SDKSession {
    Socket listener{INVALID_SOCKET};
    S host, bootstrap, secret;
    atomic<bool> live{true};
    atomic<int> volume{60};
    atomic<ULONGLONG> lastContact{GetTickCount64()};
    atomic<unsigned> syncCount{0};
    bool soak = false;
    mutex controlLock;
    deque<S> controls;
    void enqueue(S cmd) {
        lock_guard lock(controlLock);
        if (cmd == "pause" || cmd == "resume")
            erase_if(controls, [](const S &q) { return q == "pause" || q == "resume"; });
        if (cmd.starts_with("seek?"))
            erase_if(controls, [](const S &q) { return q.starts_with("seek?"); });
        if (controls.size() < 32)
            controls.push_back(move(cmd));
    }
    J sync() {
        lock_guard lock(controlLock);
        J reply = {{"volume", volume.load()}, {"commands", controls}};
        controls.clear();
        return reply;
    }
    bool diagnostic = false, initialized = false, windowed = false;
    HANDLE process = nullptr, job = nullptr;
    DWORD pid = 0;
    ULONGLONG since = GetTickCount64();
};
using SDK = shared_ptr<SDKSession>;
SDK engine;
void sdkEvent(S event);
void reportSDK(const SDK &s, S event) {
    post([s, event] {
        if (s == engine && s->live)
            sdkEvent(event);
    });
}
void replyHttp(SOCKET sock, int code, const S &payload, bool html = false) {
    S data =
        "HTTP/1.1 " + to_string(code) + (code == 200 ? " OK" : " Error") +
        "\r\nContent-Type: " + S(html ? "text/html" : "text/plain") +
        "; charset=utf-8\r\nConnection: close\r\nCache-Control: no-store\r\n"
        "X-Content-Type-Options: nosniff\r\nX-Frame-Options: DENY\r\nReferrer-Policy: no-referrer\r\n"
        "Content-Security-Policy: frame-ancestors 'none'; base-uri 'none'; form-action 'none'; object-src "
        "'none'; "
        "script-src 'unsafe-inline' https://sdk.scdn.co; frame-src https://sdk.scdn.co https://*.spotify.com; "
        "connect-src 'self' https://*.spotify.com wss://*.spotify.com https://*.scdn.co "
        "https://*.spotifycdn.com\r\n"
        "Content-Length: " +
        to_string(payload.size()) + "\r\n\r\n" + payload;
    size_t sent = 0;
    while (sent < data.size()) {
        auto n = send(sock, data.data() + sent, int(data.size() - sent), 0);
        if (n <= 0)
            break;
        sent += n;
    }
}
S sdkHTML() {
    auto r = FindResourceW(nullptr, MAKEINTRESOURCEW(45), RT_RCDATA);
    if (!r)
        throw W(L"Не найден аудиомодуль");
    S page((char *)LockResource(LoadResource(nullptr, r)), SizeofResource(nullptr, r));
    auto logo = FindResourceW(nullptr, MAKEINTRESOURCEW(16), RT_RCDATA);
    auto pos = page.find("SPOTIBLOOD_ICON");
    if (logo && pos != S::npos) {
        auto url = b64((BYTE *)LockResource(LoadResource(nullptr, logo)), SizeofResource(nullptr, logo));
        replace(url.begin(), url.end(), '-', '+');
        replace(url.begin(), url.end(), '_', '/');
        while (url.size() % 4)
            url.push_back('=');
        page.replace(pos, 15, url);
    }
    return page;
}
S headerValue(const S &hdr, const S &name) {
    size_t pos = hdr.find("\r\n" + name + ":");
    if (pos == S::npos)
        return {};
    pos += name.size() + 3;
    while (pos < hdr.size() && hdr[pos] == ' ')
        pos++;
    return hdr.substr(pos, hdr.find("\r\n", pos) - pos);
}
void requestSDK(const SDK &s, Socket &peer) {
    auto sock = peer.h;
    DWORD timeout = 2000;
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, (char *)&timeout, 4);
    setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, (char *)&timeout, 4);
    S packet;
    char buf[4096];
    while (packet.find("\r\n\r\n") == S::npos) {
        int n = recv(sock, buf, sizeof buf, 0);
        if (n <= 0 || packet.size() + n > 16384)
            return;
        packet.append(buf, n);
    }
    packet.resize(packet.find("\r\n\r\n") + 4);
    auto headers = packet;
    for (size_t i = headers.find("\r\n") + 2; i < headers.size();) {
        auto end = headers.find("\r\n", i);
        if (end == S::npos)
            break;
        auto colon = headers.find(':', i);
        for (size_t j = i; j < min(colon, end); j++)
            headers[j] = char(tolower((unsigned char)headers[j]));
        i = end + 2;
    }
    if (headerValue(headers, "host") != s->host) {
        replyHttp(sock, 403, "");
        return;
    }
    if (packet.starts_with("GET / HTTP/1.")) {
        replyHttp(sock, 200, sdkHTML(), true);
        return;
    }
    if (!packet.starts_with("POST /") || headerValue(headers, "origin") != "http://" + s->host) {
        replyHttp(sock, 403, "");
        return;
    }
    S path = packet.substr(6, packet.find(' ', 6) - 6);
    auto key = headerValue(headers, "x-spotiblood");
    if (!s->initialized && path == "init" && key == s->bootstrap) {
        s->initialized = true;
        s->bootstrap.clear();
        replyHttp(sock, 200,
                  J{{"session", s->secret},
                    {"volume", s->volume.load()},
                    {"diagnostic", s->diagnostic},
                    {"soak", s->soak}}
                      .dump());
        return;
    }
    if (!s->initialized || key != s->secret || !s->live) {
        replyHttp(sock, 403, "");
        return;
    }
    s->lastContact = GetTickCount64();
    if (path == "sync") {
        ++s->syncCount;
        replyHttp(sock, 200, s->sync().dump());
        return;
    }
    if (path == "token") {
        if (s->diagnostic) {
            replyHttp(sock, 403, "");
            return;
        }
        peer.h = INVALID_SOCKET;
        web.push([s, sock] {
            Socket pending{sock};
            if (!s->live)
                return;
            try {
                if (GetTickCount64() >= spotify.expires)
                    spotify.exchange("grant_type=refresh_token&refresh_token=" + encode(spotify.renew));
                if (s->live && !spotify.token.empty() && spotify.canStream)
                    replyHttp(sock, 200, spotify.token);
                else
                    replyHttp(sock, 403, "");
            } catch (...) {
                replyHttp(sock, 503, "");
            }
        });
        return;
    }
    replyHttp(sock, 200, "ok");
    if (path.size() <= 220)
        reportSDK(s, path);
}
void serveSDK(SDK s) {
    while (s->live) {
        fd_set set;
        FD_ZERO(&set);
        FD_SET(s->listener.h, &set);
        timeval wait{0, 250000};
        if (select(0, &set, nullptr, nullptr, &wait) <= 0)
            continue;
        Socket peer{accept(s->listener.h, nullptr, nullptr)};
        if (peer.h != INVALID_SOCKET)
            try {
                requestSDK(s, peer);
            } catch (...) {
            }
    }
}
W findBrowser() {
    for (auto file :
         {L"Google\\Chrome\\Application\\chrome.exe", L"Microsoft\\Edge\\Application\\msedge.exe"}) {
        for (auto folder : {FOLDERID_ProgramFiles, FOLDERID_ProgramFilesX86, FOLDERID_LocalAppData}) {
            PWSTR dir = nullptr;
            if (FAILED(SHGetKnownFolderPath(folder, 0, nullptr, &dir)))
                continue;
            auto path = fs::path(dir) / file;
            CoTaskMemFree(dir);
            error_code ec;
            if (fs::is_regular_file(path, ec))
                return path.wstring();
        }
    }
    return {};
}
HWND sdkWindow(const SDK &s) {
    if (!s || !s->process || WaitForSingleObject(s->process, 0) != WAIT_TIMEOUT)
        return nullptr;
    struct Search {
        DWORD pid;
        HWND window;
    } ctx{s->pid, nullptr};
    EnumWindows(
        [](HWND h, LPARAM l) -> BOOL {
            auto &ctx = *(Search *)l;
            DWORD pid = 0;
            GetWindowThreadProcessId(h, &pid);
            if (ctx.pid != pid)
                return TRUE;
            wchar_t cls[120]{};
            GetClassNameW(h, cls, 120);
            if (W(cls) == L"Chrome_WidgetWin_1" && !GetWindow(h, GW_OWNER)) {
                ctx.window = h;
                return FALSE;
            }
            return TRUE;
        },
        (LPARAM)&ctx);
    return ctx.window;
}
void stopBrowser() {
    auto s = move(engine);
    if (!s)
        return;
    s->live = false;
    if (s->windowed) {
        if (HWND h = sdkWindow(s))
            PostMessageW(h, WM_CLOSE, 0, 0);
    }
    if (s->process) {
        WaitForSingleObject(s->process, 450);
        CloseHandle(s->process);
        s->process = nullptr;
    }
    if (s->job) {
        CloseHandle(s->job);
        s->job = nullptr;
    }
}
void launchBrowser(int vol, bool diagnostic = false, bool windowed = false, bool soak = false) {
    if (engine)
        return;
    auto browser = findBrowser();
    if (browser.empty())
        throw W(L"Для звука нужен Chrome или Edge");
    WSADATA info{};
    static int init = WSAStartup(MAKEWORD(2, 2), &info);
    if (init)
        throw W(L"Недоступна сеть Windows");
    auto s = make_shared<SDKSession>();
    s->diagnostic = diagnostic;
    s->soak = soak;
    s->windowed = windowed;
    s->volume = vol;
    s->bootstrap = nonce();
    s->secret = nonce();
    s->listener.h = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    int len = sizeof a;
    BOOL yes = TRUE;
    setsockopt(s->listener.h, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (char *)&yes, sizeof yes);
    if (::bind(s->listener.h, (sockaddr *)&a, sizeof a) || listen(s->listener.h, 8) ||
        getsockname(s->listener.h, (sockaddr *)&a, &len))
        throw W(L"Не удалось запустить локальный аудиомодуль");
    s->host = "127.0.0.1:" + to_string(ntohs(a.sin_port));
    W command = L"\"" + browser + L"\" --user-data-dir=\"" + (root / L"PlaybackProfile").wstring() +
                L"\" "
                L"--no-first-run --no-default-browser-check --disable-background-mode --disable-extensions "
                L"--disable-background-timer-throttling --window-size=450,365 "
                L"--autoplay-policy=no-user-gesture-required " +
                (windowed ? L"--app=http://" : L"--headless=new http://") + wide(s->host) + L"/#" +
                wide(s->bootstrap);
    STARTUPINFOW si{sizeof si};
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = windowed ? SW_SHOWNOACTIVATE : SW_HIDE;
    PROCESS_INFORMATION pi{};
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    s->job = CreateJobObjectW(nullptr, nullptr);
    if (!s->job ||
        !SetInformationJobObject(s->job, JobObjectExtendedLimitInformation, &limits, sizeof limits) ||
        !CreateProcessW(browser.c_str(), command.data(), nullptr, nullptr, FALSE, CREATE_SUSPENDED, nullptr,
                        nullptr, &si, &pi)) {
        if (s->job)
            CloseHandle(s->job);
        throw W(L"Не удалось открыть браузер для воспроизведения");
    }
    if (!AssignProcessToJobObject(s->job, pi.hProcess)) {
        TerminateProcess(pi.hProcess, 1);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        CloseHandle(s->job);
        throw W(L"Не удалось подключить аудиомодуль к Spotiblood");
    }
    s->pid = pi.dwProcessId;
    s->process = pi.hProcess;
    engine = s;
    thread(serveSDK, s).detach();
    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);
}
