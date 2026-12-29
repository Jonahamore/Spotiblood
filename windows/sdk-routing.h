#pragma once
W sdkStatus = L"Звук включится при первом треке. Нужен Spotify Premium.";
W sdkDevice;
J sdkPending;
bool sdkWaiting = false, sdkGesture = false;
int sdkDiagnostic = 0;
void shutdownSDK() {
    stopBrowser();
    sdkDevice.clear();
    sdkPending = {};
    sdkWaiting = sdkGesture = false;
    sdkStatus = L"Звук включится при первом треке. Нужен Spotify Premium.";
}
void useBrowser() {
    selectOutput(false);
    if (soloProcess)
        stopSolo();
    autoSolo = false;
    preferPC = false;
    useSDK = true;
    showSetup = false;
    advancedAudio = false;
    save();
    refresh();
}
void loginClick() {
    if (!useSDK && !online)
        useBrowser();
    go({Login});
    if (simpleLogin() && !waiting)
        signIn();
}
void sdkFail(W msg) {
    shutdownSDK();
    sdkStatus = msg;
    if (remote)
        running = false;
    tell(msg);
}
void startSDK() {
    if (!useSDK || engine || !online || !streamPermission)
        return;
    try {
        launchBrowser(rVolume);
        sdkStatus = L"Подключаю Spotify к этому компьютеру…";
        tell(sdkStatus);
    } catch (W e) {
        sdkFail(e);
    }
}
void sdkCommand(S action, W verb, J body) {
    if (!streamPermission || !online) {
        if (action == "play") {
            sdkWaiting = true;
            sdkPending = body;
            if (remote)
                running = false;
            loginClick();
        }
        return;
    }
    if (action.starts_with("volume?")) {
        if (engine)
            engine->volume = rVolume;
        return;
    }
    if (!engine || sdkDevice.empty()) {
        if (action == "pause") {
            sdkWaiting = false;
            sdkPending = {};
            return;
        }
        if (action != "play") {
            tell(L"Сначала выбери трек");
            return;
        }
        sdkPending = body;
        sdkWaiting = true;
        if (remote)
            running = false;
        startSDK();
        return;
    }
    auto launch = engine;
    auto id = sdkDevice;
    if (action == "play") {
        running = true;
        lastTick = GetTickCount64();
        remote = true;
    }
    call(
        playbackPath(action, id), verb, body,
        [launch](J) {
            if (launch == engine)
                nextPoll = GetTickCount64() + 950;
        },
        [launch, action](W err) {
            if (launch != engine)
                return;
            if (action == "play")
                running = false;
            if (err.starts_with(L"Выбери активное"))
                sdkFail(L"Spotify потерял аудиомодуль. Нажми воспроизведение ещё раз.");
            else {
                nextPoll = GetTickCount64() + 1100;
                tell(err);
            }
        });
}
void sdkEvent(S path) {
    if (!engine)
        return;
    if (engine->diagnostic) {
        if (path == "diagnostic-ok")
            sdkDiagnostic = 1;
        else if (path == "diagnostic-error" || path == "script" || path == "offline")
            sdkDiagnostic = -1;
        return;
    }
    if (!useSDK)
        return;
    if (path.starts_with("ready/")) {
        auto id = path.substr(6);
        if (id.size() < 8 || id.size() > 128 ||
            !all_of(id.begin(), id.end(), [](unsigned char c) { return isalnum(c) || c == '-' || c == '_'; }))
            return;
        sdkDevice = wide(id);
        device = L"Spotiblood";
        chosen = sdkDevice;
        sdkStatus = L"Готово. Этот компьютер подключён к Spotify.";
        if (auto h = sdkWindow(engine))
            ShowWindowAsync(h, SW_HIDE);
        note.clear();
        if (sdkWaiting) {
            sdkWaiting = false;
            J play = move(sdkPending);
            sdkCommand("play", L"PUT", move(play));
        }
        refresh();
        return;
    }
    if (path == "gesture") {
        sdkGesture = true;
        if (auto h = sdkWindow(engine)) {
            ShowWindowAsync(h, SW_RESTORE);
            SetForegroundWindow(h);
        }
        tell(L"Нажми «Включить звук» в окне плеера");
        return;
    }
    if (path == "activated") {
        sdkGesture = false;
        if (auto h = sdkWindow(engine))
            ShowWindowAsync(h, SW_HIDE);
        return;
    }
    if (path == "auth") {
        streamPermission = false;
        sdkFail(L"Для звука снова войди в Spotify.");
        return;
    }
    if (path == "drm") {
        sdkFail(L"Разреши защищённый контент в Chrome и повтори запуск.");
        return;
    }
    if (path == "premium") {
        sdkFail(L"Для прослушивания через Spotify нужен Premium.");
        return;
    }
    if (path == "script") {
        sdkFail(L"Не удалось загрузить Spotify SDK. Проверь подключение.");
        return;
    }
    if (path == "offline") {
        sdkFail(L"Аудиомодуль отключился. Нажми воспроизведение ещё раз.");
        return;
    }
    if (path == "playback") {
        running = false;
        tell(L"Spotify не смог воспроизвести этот трек.");
        return;
    }
    if (path.starts_with("state/") && remote && !sdkDevice.empty()) {
        replace(path.begin(), path.end(), '/', ' ');
        istringstream input(path);
        S type, id;
        int play, ms, len;
        if (input >> type >> id >> play >> ms >> len && len > 0 && ms >= 0) {
            if (current.id == L"spotify:track:" + wide(id) || current.id == L"spotify:episode:" + wide(id)) {
                positionMs = min(len, ms);
                lengthMs = len;
                running = play == 1;
                lastTick = GetTickCount64();
            } else
                nextPoll = GetTickCount64() + 500;
            refresh();
        }
    }
}
void sdkTick(ULONGLONG now) {
    if (!engine || engine->diagnostic)
        return;
    if (engine->process && WaitForSingleObject(engine->process, 0) == WAIT_OBJECT_0) {
        sdkFail(L"Аудиомодуль закрыт. Нажми воспроизведение, чтобы открыть.");
        return;
    }
    if (sdkDevice.empty() && now - engine->since > 40000) {
        sdkFail(L"Spotify долго не отвечает. Проверь сеть и попробуй ещё раз.");
        return;
    }
    if (!sdkGesture && now - engine->since < 6500)
        if (auto h = sdkWindow(engine); h && IsWindowVisible(h))
            ShowWindowAsync(h, SW_HIDE);
}
