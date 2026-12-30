#pragma once
// Spotify Personal Web API. All requests run on the web worker, apart from
// image downloads (no bearer token) and the interactive loopback listener.
S encode(const S &s) {
    S v;
    for (unsigned char c : s)
        if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~')
            v += c;
        else {
            char b[4];
            sprintf_s(b, "%%%02X", c);
            v += b;
        }
    return v;
}
S enc(W s) {
    return encode(utf(s));
}
S unescape(S s) {
    S r;
    for (size_t i = 0; i < s.size(); i++)
        if (s[i] == '%' && i + 2 < s.size()) {
            r += char(strtol(s.substr(i + 1, 2).c_str(), nullptr, 16));
            i += 2;
        } else
            r += s[i] == ' ' ? '+' : s[i];
    return r;
}
S parameter(S url, S name) {
    auto n = url.find('?');
    if (n == S::npos)
        return {};
    url = "&" + url.substr(n + 1);
    n = url.find("&" + name + "=");
    if (n == S::npos)
        return {};
    n += name.size() + 2;
    return unescape(url.substr(n, url.find('&', n) - n));
}
S b64(BYTE *p, DWORD len) {
    DWORD n = 0;
    DWORD flags = CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF;
    CryptBinaryToStringA(p, len, flags, nullptr, &n);
    S s(n, 0);
    CryptBinaryToStringA(p, len, flags, s.data(), &n);
    s.resize(n);
    replace(s.begin(), s.end(), '+', '-');
    replace(s.begin(), s.end(), '/', '_');
    while (s.ends_with('='))
        s.pop_back();
    return s;
}
S nonce() {
    BYTE buf[48];
    if (BCryptGenRandom(nullptr, buf, sizeof buf, BCRYPT_USE_SYSTEM_PREFERRED_RNG))
        throw W(L"Ошибка генератора Windows");
    return b64(buf, sizeof buf);
}
S challenge(S verifier) {
    BYTE hash[32];
    if (BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, (PUCHAR)verifier.data(), (ULONG)verifier.size(), hash,
                   32))
        throw W(L"Ошибка PKCE");
    return b64(hash, 32);
}
S protect(S s, bool save) {
    DATA_BLOB in{(DWORD)s.size(), (BYTE *)s.data()}, out{};
    BOOL ok =
        save ? CryptProtectData(&in, L"Spotiblood", nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out)
             : CryptUnprotectData(&in, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out);
    if (!ok)
        throw W(L"Не удалось открыть хранилище Windows. Повтори вход.");
    S result((char *)out.pbData, out.cbData);
    SecureZeroMemory(out.pbData, out.cbData);
    LocalFree(out.pbData);
    return result;
}
struct Internet {
    HINTERNET h;
    ~Internet() {
        if (h)
            WinHttpCloseHandle(h);
    }
};
struct Response {
    DWORD status = 0;
    S data;
    int retry = 0;
};
#include "transport.h"
Response request(W host, W path, W method = L"GET", S body = {}, S token = {}, bool form = false) {
    static HINTERNET session =
        WinHttpOpen(L"Spotiblood-Windows/0.7.0", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0);
    Internet c{WinHttpConnect(session, host.c_str(), 443, 0)};
    Internet r{WinHttpOpenRequest(c.h, method.c_str(), path.c_str(), nullptr, WINHTTP_NO_REFERER,
                                  WINHTTP_DEFAULT_ACCEPT_TYPES,
                                  WINHTTP_FLAG_SECURE | WINHTTP_FLAG_ESCAPE_DISABLE)};
    DWORD policy = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
    WinHttpSetOption(r.h, WINHTTP_OPTION_REDIRECT_POLICY, &policy, sizeof policy);
    WinHttpSetTimeouts(r.h, 5000, 7000, 12000, 15000);
    W hdr =
        form ? L"Content-Type: application/x-www-form-urlencoded\r\n" : L"Content-Type: application/json\r\n";
    if (token.size())
        hdr += L"Authorization: Bearer " + wide(token) + L"\r\n";
    if (!WinHttpSendRequest(r.h, hdr.c_str(), (DWORD)-1, body.empty() ? nullptr : body.data(),
                            (DWORD)body.size(), (DWORD)body.size(), 0) ||
        !WinHttpReceiveResponse(r.h, nullptr)) {
        auto err = GetLastError();
        if (err == ERROR_WINHTTP_CLIENT_CERT_NO_PRIVATE_KEY)
            return alternate(host, path, method, body, hdr);
        throw W(L"Нет связи со Spotify · Windows ") + to_wstring(err);
    }
    Response out;
    DWORD len = 4;
    WinHttpQueryHeaders(r.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &out.status, &len,
                        nullptr);
    len = 4;
    WinHttpQueryHeaders(r.h, WINHTTP_QUERY_RETRY_AFTER | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &out.retry, &len,
                        nullptr);
    char buf[16384];
    DWORD n = 0;
    while (true) {
        if (!WinHttpReadData(r.h, buf, sizeof buf, &n))
            throw W(L"Соединение прервано");
        if (!n)
            break;
        out.data.append(buf, n);
        if (out.data.size() > 16000000)
            throw W(L"Слишком большой ответ");
    }
    return out;
}
S str(const J &j, const char *k) {
    auto p = j.find(k);
    return p != j.end() && p->is_string() ? p->get<S>() : S();
}
int num(const J &j, const char *k) {
    auto p = j.find(k);
    return p != j.end() && p->is_number() ? p->get<int>() : 0;
}
const J &get(const J &j, const char *k) {
    static const J null;
    auto p = j.find(k);
    return p == j.end() ? null : *p;
}
W field(const J &j, const char *k) {
    return wide(str(j, k));
}
W cover(const J &j) {
    W url;
    for (auto &i : get(j, "images")) {
        if (!url.size() || num(i, "width") >= 240)
            url = field(i, "url");
    }
    return url;
}
Item parseItem(const J &j) {
    if (get(j, "is_local") == true || field(j, "uri").starts_with(L"spotify:local:"))
        return {};
    Item t{field(j, "uri"), field(j, "name"),     L"", field(get(j, "album"), "name"),
           cover(j),        num(j, "duration_ms")};
    if (t.pic.empty())
        t.pic = cover(get(j, "album"));
    for (auto &a : get(j, "artists")) {
        if (t.by.size())
            t.by += L", ";
        t.by += field(a, "name");
    }
    auto type = str(j, "type");
    if (type == "artist")
        t.by = L"Исполнитель";
    if (type == "playlist") {
        t.by = field(get(j, "owner"), "display_name");
        if (t.by.empty())
            t.by = L"Плейлист";
    }
    if (type == "show")
        t.by = field(j, "publisher");
    if (type == "episode")
        t.by = field(get(j, "show"), "name");
    return t;
}
List parseList(const J &arr) {
    List list;
    for (auto &j : arr) {
        const J *p = &j;
        if (!j.contains("uri"))
            for (auto key : {"item", "track", "album", "episode", "show"})
                if (get(j, key).is_object()) {
                    p = &get(j, key);
                    break;
                }
        auto t = parseItem(*p);
        if (t.cloud() && !t.id.starts_with(L"spotify:local:"))
            list.push_back(move(t));
    }
    return list;
}
constexpr auto redirect = "http://127.0.0.1:43821/callback";
const S scopes = "streaming user-read-email user-read-private user-library-read user-library-modify "
                 "user-read-recently-played "
                 "user-follow-read playlist-read-private playlist-read-collaborative playlist-modify-private "
                 "playlist-modify-public user-read-playback-state user-modify-playback-state";
struct Socket {
    SOCKET h;
    ~Socket() {
        if (h != INVALID_SOCKET)
            closesocket(h);
    }
};
atomic<int> authId = 0;
S waitCode(S client, S verifier, int id) {
    WSADATA w{};
    static int startup = WSAStartup(MAKEWORD(2, 2), &w);
    if (startup)
        throw W(L"Недоступна сеть Windows");
    Socket srv{socket(AF_INET, SOCK_STREAM, IPPROTO_TCP)};
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    a.sin_port = htons(43821);
    BOOL exclusive = TRUE;
    setsockopt(srv.h, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (char *)&exclusive, sizeof exclusive);
    if (::bind(srv.h, (sockaddr *)&a, sizeof a) || listen(srv.h, 4))
        throw W(L"Порт 43821 занят. Закрой второй экземпляр и повтори вход.");
    auto state = nonce();
    W url = wide("https://accounts.spotify.com/authorize?response_type=code&client_id=" + encode(client) +
                 "&redirect_uri=" + encode(redirect) + "&code_challenge_method=S256&code_challenge=" +
                 challenge(verifier) + "&state=" + state + "&scope=" + encode(scopes));
    post([url] { browse(url); });
    auto end = GetTickCount64() + 180000;
    while (GetTickCount64() < end && id == authId) {
        fd_set f;
        FD_ZERO(&f);
        FD_SET(srv.h, &f);
        timeval dt{0, 250000};
        if (select(0, &f, nullptr, nullptr, &dt) <= 0)
            continue;
        Socket peer{accept(srv.h, nullptr, nullptr)};
        if (peer.h == INVALID_SOCKET)
            continue;
        DWORD timeout = 2000;
        setsockopt(peer.h, SOL_SOCKET, SO_RCVTIMEO, (char *)&timeout, 4);
        S line;
        char buf[4096];
        while (line.find("\r\n") == S::npos && line.size() < 8192) {
            int n = recv(peer.h, buf, sizeof buf, 0);
            if (n <= 0)
                break;
            line.append(buf, n);
        }
        if (!line.starts_with("GET /callback?"))
            continue;
        S target = line.substr(4, line.find(' ', 4) - 4);
        if (parameter(target, "state") != state)
            continue;
        S code = parameter(target, "code");
        S reply = "HTTP/1.1 200 OK\r\nContent-Type: text/plain; charset=utf-8\r\nCache-Control: "
                  "no-store\r\nConnection: close\r\n\r\n";
        reply += code.empty() ? "Вход отменён." : "Вернись в Spotiblood. Эту вкладку можно закрыть.";
        send(peer.h, reply.data(), (int)reply.size(), 0);
        if (code.empty())
            throw W(L"Вход отменён");
        return code;
    }
    throw W(L"Время входа истекло");
}
S spotifyResource(W raw) {
    S value = utf(raw), prefix = "https://open.spotify.com/";
    if (value.starts_with(prefix)) {
        value.erase(0, prefix.size());
        if (value.starts_with("intl-") && value.find('/') != S::npos)
            value.erase(0, value.find('/') + 1);
    } else if (value.starts_with("spotify:")) {
        value.erase(0, 8);
        replace(value.begin(), value.end(), ':', '/');
    } else
        return {};
    value = value.substr(0, value.find_first_of("?#"));
    auto slash = value.find('/');
    if (slash == S::npos)
        return {};
    auto type = value.substr(0, slash), id = value.substr(slash + 1);
    if (id.size() != 22 || !all_of(id.begin(), id.end(), [](unsigned char c) { return isalnum(c); }))
        return {};
    for (auto allowed : {"track", "artist", "album", "playlist", "show", "episode"})
        if (type == allowed)
            return type + "s/" + id;
    return {};
}
// Player writes have no return value. A successful HTTP status is the acknowledgement.
// Personal Web API also returns 200 with a non-JSON payload for some controls.
J decodeReply(const Response &r, const S &path, const W &verb) {
    if (r.status == 204 || r.status == 205 || r.data.find_first_not_of(" \t\r\n") == S::npos)
        return {};
    if (verb != L"GET" && (path == "me/player" || path.starts_with("me/player/")))
        return {};
    J data = J::parse(r.data, nullptr, false);
    if (data.is_discarded())
        throw W(L"Spotify вернул нечитаемые данные · HTTP ") + to_wstring(r.status);
    return data;
}
struct Spotify {
    function<J(S, W, J)> fixture;
    S client, token, renew;
    bool canStream = false;
    ULONGLONG expires = 0, retry = 0;
    void exchange(S fields, bool persist = true) {
        auto r = request(L"accounts.spotify.com", L"/api/token", L"POST",
                         "client_id=" + encode(client) + "&" + fields, "", true);
        if (r.status != 200)
            throw W(L"Spotify отклонил вход. Проверь Client ID и Redirect URI · ") + to_wstring(r.status);
        J j = J::parse(r.data);
        if (j.contains("scope"))
            canStream = (" " + str(j, "scope") + " ").find(" streaming ") != S::npos;
        else if (fields.starts_with("grant_type=authorization_code"))
            canStream = true;
        token = str(j, "access_token");
        if (str(j, "refresh_token").size())
            renew = str(j, "refresh_token");
        if (token.empty() || renew.empty())
            throw W(L"Не получен токен Spotify");
        expires = GetTickCount64() + max(1, num(j, "expires_in") - 60) * 1000ULL;
        if (persist)
            saveSession();
    }
    void saveSession() {
        try {
            writeFile(root / L"session.bin", protect(J::array({client, renew, canStream}).dump(), true));
        } catch (...) {
            DeleteFileW((root / L"session.bin").c_str());
            complain(L"Windows не сохранила вход. Он действует до закрытия приложения.");
        }
    }
    void restore() {
        J a = J::parse(protect(readFile(root / L"session.bin"), false));
        client = a.at(0);
        renew = a.at(1);
        canStream = a.size() > 2 && a.at(2).get<bool>();
    }
    J api(S path, W method = L"GET", J payload = {}) {
        if (testing && fixture)
            return fixture(path, method, payload);
        if (retry > GetTickCount64())
            throw W(L"Лимит Spotify. Подожди ") + to_wstring((retry - GetTickCount64()) / 1000 + 1) + L" с";
        for (int attempt = 0; attempt < 2; attempt++) {
            if (GetTickCount64() >= expires) {
                if (renew.empty())
                    throw W(L"Подключи Spotify");
                exchange("grant_type=refresh_token&refresh_token=" + encode(renew));
            }
            auto r = request(L"api.spotify.com", wide("/v1/" + path), method,
                             payload.is_null() ? "" : payload.dump(), token);
            if (r.status == 401) {
                expires = 0;
                continue;
            }
            if (r.status == 429) {
                retry = GetTickCount64() + max(30, r.retry) * 1000ULL;
                throw W(L"Лимит запросов Spotify. Попробуй позже.");
            }
            if (r.status == 404 && path.starts_with("me/player"))
                throw W(L"Выбери активное устройство в разделе «Устройства»");
            if (r.status == 403)
                throw W(L"Spotify запретил действие. Проверь Premium и права доступа.");
            if (r.status < 200 || r.status >= 300)
                throw W(L"Запрос отклонён Spotify · ") + to_wstring(r.status);
            return decodeReply(r, path, method);
        }
        throw W(L"Повтори вход в Spotify");
    }
} spotify;
S tail(W id) {
    return enc(id.substr(id.rfind(':') + 1));
}
#include "soloist.h"
HANDLE soloProcess = nullptr, soloJob = nullptr;
bool soloSetup = false;
W soloPath;
void stopSolo() {
    ++soloEpoch;
    soloBusy = false;
    soloState = SoloState::Off;
    soloStatus = L"Звук на ПК выключен.";
    if (soloJob) {
        CloseHandle(soloJob);
        if (soloProcess)
            WaitForSingleObject(soloProcess, 500);
    }
    if (soloProcess)
        CloseHandle(soloProcess);
    soloJob = soloProcess = nullptr;
}
void startSolo(bool setup) {
    if (soloPath.empty()) {
        tell(L"Сначала выбери soloist.exe");
        return;
    }
    if (!signedSoloist(soloPath)) {
        soloMessage(SoloState::Failed, L"Не удалось проверить подпись Spotify AB. Выбери официальный файл.");
        tell(soloStatus);
        return;
    }
    stopSolo();
    STARTUPINFOW si{sizeof si};
    PROCESS_INFORMATION pi{};
    W cmd = L"\"" + soloPath + L"\" " +
            (setup ? W(L"setup-api-key")
                   : W(L"--device-name \"") + soloName +
                         L"\" --integrator-name Spotiblood --ws 127.0.0.1:0 "
                         L"--cache-size 500");
    HANDLE job = CreateJobObjectW(nullptr, nullptr);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION info{};
    info.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (!job || !SetInformationJobObject(job, JobObjectExtendedLimitInformation, &info, sizeof info) ||
        !CreateProcessW(soloPath.c_str(), cmd.data(), nullptr, nullptr, FALSE,
                        CREATE_SUSPENDED | (setup ? CREATE_NEW_CONSOLE : CREATE_NO_WINDOW), nullptr,
                        fs::path(soloPath).parent_path().c_str(), &si, &pi)) {
        if (job)
            CloseHandle(job);
        tell(L"Не удалось запустить Soloist. Проверь путь.");
        return;
    }
    if (!AssignProcessToJobObject(job, pi.hProcess)) {
        TerminateProcess(pi.hProcess, 1);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        CloseHandle(job);
        tell(L"Не удалось создать процесс Soloist");
        return;
    }
    soloJob = job;
    soloProcess = pi.hProcess;
    soloSetup = setup;
    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);
    soloStarted = GetTickCount64();
    soloProbeAt = soloStarted + 750;
    soloMessage(setup ? SoloState::Key : SoloState::Starting,
                setup ? L"Вставь ключ в окне Soloist и нажми Enter. Символы будут скрыты."
                      : L"Запускаю звук на этом ПК…");
}
