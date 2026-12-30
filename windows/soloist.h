#pragma once
#include <wintrust.h>
#include <softpub.h>
#pragma comment(lib, "wintrust.lib")

// Verify the signed file before starting the automatically discovered helper.
bool signedSoloist(const W &path) {
    WINTRUST_FILE_INFO file{};
    file.cbStruct = sizeof(file);
    file.pcwszFilePath = path.c_str();
    WINTRUST_DATA data{};
    data.cbStruct = sizeof(data);
    data.dwUIChoice = WTD_UI_NONE;
    data.fdwRevocationChecks = WTD_REVOKE_NONE;
    data.dwProvFlags = WTD_CACHE_ONLY_URL_RETRIEVAL;
    data.dwUnionChoice = WTD_CHOICE_FILE;
    data.pFile = &file;
    data.dwStateAction = WTD_STATEACTION_VERIFY;
    GUID action = WINTRUST_ACTION_GENERIC_VERIFY_V2;
    bool valid = WinVerifyTrust(nullptr, &action, &data) == ERROR_SUCCESS;
    bool spotifySigner = false;
    if (valid) {
        auto provider = WTHelperProvDataFromStateData(data.hWVTStateData);
        auto signer = provider ? WTHelperGetProvSignerFromChain(provider, 0, FALSE, 0) : nullptr;
        auto cert = signer ? WTHelperGetProvCertFromChain(signer, 0) : nullptr;
        wchar_t name[256]{};
        if (cert && CertGetNameStringW(cert->pCert, CERT_NAME_SIMPLE_DISPLAY_TYPE, 0, nullptr, name, 256))
            spotifySigner = W(name) == L"Spotify AB";
    }
    data.dwStateAction = WTD_STATEACTION_CLOSE;
    WinVerifyTrust(nullptr, &action, &data);
    return valid && spotifySigner;
}
fs::path soloData() {
    return testing ? root / L"mock-solo" : root.parent_path() / L"soloist" / L"data";
}
enum class SoloState { Off, Key, Starting, Pair, Ready, Failed };
SoloState soloState = SoloState::Off;
W soloStatus = L"Для воспроизведения без браузера подключи Spotify Soloist.";
constexpr auto soloName = L"Spotiblood PC";
bool preferPC = true, soloBusy = false, showSetup = false;
ULONGLONG soloProbeAt = 0, soloStarted = 0;
atomic<unsigned> soloEpoch = 0;
void soloMessage(SoloState state, W s) {
    soloState = state;
    soloStatus = move(s);
    refresh();
}
// Every socket is local, unauthenticated by design, and receives no Spotify access tokens.
// A new connection begins with auth_state, followed by playback_state when paired.
class SoloSocket {
    Internet http{nullptr}, connection{nullptr}, requestHandle{nullptr}, socketHandle{nullptr};
    static void require(bool ok) {
        if (!ok)
            throw W(L"Нет ответа от Soloist на этом ПК");
    }
    J receiveJson() {
        S data;
        char buf[8192];
        DWORD n = 0;
        WINHTTP_WEB_SOCKET_BUFFER_TYPE type;
        do {
            require(WinHttpWebSocketReceive(socketHandle.h, buf, sizeof buf, &n, &type) == NO_ERROR);
            require(type == WINHTTP_WEB_SOCKET_UTF8_FRAGMENT_BUFFER_TYPE ||
                    type == WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE);
            data.append(buf, n);
            require(data.size() < 1048576);
        } while (type == WINHTTP_WEB_SOCKET_UTF8_FRAGMENT_BUFFER_TYPE);
        auto j = J::parse(data, nullptr, false);
        require(j.is_object());
        return j;
    }

  public:
    bool logged = false, active = false;
    SoloSocket() {
        int port = atoi(readFile(soloData() / L"ws.port").c_str());
        require(port > 0 && port <= 65535);
        http.h = WinHttpOpen(L"Spotiblood/0.7.0", WINHTTP_ACCESS_TYPE_NO_PROXY, nullptr, nullptr, 0);
        require(http.h != nullptr);
        WinHttpSetTimeouts(http.h, 1000, 1200, 2000, 2500);
        connection.h = WinHttpConnect(http.h, L"127.0.0.1", (INTERNET_PORT)port, 0);
        requestHandle.h = WinHttpOpenRequest(connection.h, L"GET", L"/", nullptr, nullptr, nullptr, 0);
        DWORD policy = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
        require(WinHttpSetOption(requestHandle.h, WINHTTP_OPTION_REDIRECT_POLICY, &policy, sizeof policy));
        require(WinHttpSetOption(requestHandle.h, WINHTTP_OPTION_UPGRADE_TO_WEB_SOCKET, nullptr, 0));
        require(WinHttpSendRequest(requestHandle.h, nullptr, 0, nullptr, 0, 0, 0) &&
                WinHttpReceiveResponse(requestHandle.h, nullptr));
        socketHandle.h = WinHttpWebSocketCompleteUpgrade(requestHandle.h, 0);
        require(socketHandle.h != nullptr);
        auto j = receiveJson();
        require(str(j, "type") == "auth_state" && field(j, "device_name") == soloName);
        logged = j.value("logged_in", false);
        active = j.value("is_active", false);
    }
    ~SoloSocket() {
        if (socketHandle.h)
            WinHttpWebSocketShutdown(socketHandle.h, WINHTTP_WEB_SOCKET_SUCCESS_CLOSE_STATUS, nullptr, 0);
    }
    J snapshot() {
        require(logged);
        auto j = receiveJson();
        require(str(j, "type") == "playback_state");
        return j;
    }
    void sendCommand(S name, J payload = J::object()) {
        if (!logged)
            throw W(L"Выбери «Spotiblood PC» в приложении Spotify на ПК или телефоне");
        payload["type"] = "command";
        payload["command"] = name;
        S msg = payload.dump();
        require(WinHttpWebSocketSend(socketHandle.h, WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE, msg.data(),
                                     (DWORD)msg.size()) == NO_ERROR);
        for (int i = 0; i < 32; i++) {
            auto ack = receiveJson();
            auto type = str(ack, "type");
            if (type == "error")
                throw W(L"Soloist отклонил команду. Проверь привязку в настройках.");
            if (type == "command_result" && str(ack, "command") == name)
                return;
        }
        throw W(L"Soloist не подтвердил команду");
    }
};
W pcDevice(const J &response) {
    W id;
    for (const auto &d : get(response, "devices")) {
        if (field(d, "name") != soloName || str(d, "id").empty() || d.value("is_restricted", false))
            continue;
        if (d.value("is_active", false))
            return field(d, "id");
        if (!id.empty())
            throw W(L"Найдено несколько устройств Spotiblood. Выбери нужное в «Устройствах».");
        id = field(d, "id");
    }
    return id;
}
S playbackPath(const S &action, const W &target) {
    S path = "me/player/" + action;
    if (!target.empty())
        path += (path.find('?') == S::npos ? "?" : "&") + S("device_id=") + enc(target);
    return path;
}
S firstUri(const J &body) {
    const J &uris = get(body, "uris");
    if (uris.is_array() && !uris.empty() && uris.at(0).is_string())
        return uris.at(0).get<S>();
    return str(get(body, "offset"), "uri");
}
void singlePlay(SoloSocket &socket, const J &body) {
    auto uri = firstUri(body);
    if (uri.empty())
        socket.sendCommand("play");
    else
        socket.sendCommand("play", {{"uri", uri}});
}
void soloControl(SoloSocket &ws, S action) {
    if (action == "next")
        ws.sendCommand("skip_next");
    else if (action == "previous")
        ws.sendCommand("skip_prev");
    else if (action == "pause" || action == "play")
        ws.sendCommand(action);
    else if (action.starts_with("seek?"))
        ws.sendCommand("seek", {{"position_ms", stoi(parameter(action, "position_ms"))}});
    else if (action.starts_with("volume?"))
        ws.sendCommand("set_volume", {{"volume", stoi(parameter(action, "volume_percent"))}});
    else if (action.starts_with("queue?"))
        ws.sendCommand("add_to_queue", {{"uri", parameter(action, "uri")}});
    else if (action.starts_with("shuffle?"))
        ws.sendCommand("set_shuffle", {{"enabled", parameter(action, "state") == "true"}});
    else if (action.starts_with("repeat?")) {
        auto state = parameter(action, "state");
        if (state == "track") {
            ws.sendCommand("set_repeat_context", {{"enabled", false}});
            ws.sendCommand("set_repeat_track", {{"enabled", true}});
        } else {
            ws.sendCommand("set_repeat_track", {{"enabled", false}});
            ws.sendCommand("set_repeat_context", {{"enabled", state == "context"}});
        }
    } else
        throw W(L"Команда не поддерживается Soloist");
}
