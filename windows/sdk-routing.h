#pragma once
W sdkStatus = L"Звук включится при первом треке. Нужен Spotify Premium.";
W sdkDevice;
J sdkPending;
bool sdkWaiting = false, sdkGesture = false;
int sdkDiagnostic = 0;
ULONGLONG sdkRequested = 0, sdkProgress = 0;
W sdkTrack, sdkExpected;
int sdkPos = -1;
bool sdkPaused = false, sdkHidden = false;
J sdkLastPlay;
ULONGLONG sdkOfflineSince = 0;
deque<ULONGLONG> sdkRestarts;
J resumeBody(const J &saved, W uri, int pos) {
    J body = saved;
    if (!body.is_object())
        body = J::object();
    if (!uri.starts_with(L"spotify:track:") && !uri.starts_with(L"spotify:episode:"))
        return body;
    auto id = utf(uri);
    if (body.contains("context_uri"))
        body["offset"] = {{"uri", id}};
    else {
        J next = J::array();
        if (get(body, "uris").is_array())
            for (auto &song : get(body, "uris"))
                if (!next.empty() || song == id)
                    next.push_back(song);
        if (next.empty())
            next.push_back(id);
        body = {{"uris", next}};
    }
    body["position_ms"] = max(0, pos);
    return body;
}
void sdkInfo(W text) {
    if (sdkStatus == text)
        return;
    sdkStatus = move(text);
    // A single local status line. Never include account, track or session data.
    try {
        writeFile(root / L"audio-status.txt", utf(sdkStatus));
    } catch (...) {
    }
    refresh();
}
void sdkShow(bool enable) {
    sdkGesture = enable;
    if (!engine || !engine->windowed) {
        sdkHidden = true;
        return;
    }
    engine->enqueue(enable ? "activate" : "hide-button");
    if (auto h = sdkWindow(engine)) {
        ShowWindowAsync(h, enable ? SW_RESTORE : SW_HIDE);
        if (enable)
            SetForegroundWindow(h);
    }
    sdkHidden = !enable;
}
void sdkResetMotion() {
    sdkPos = -1;
    sdkRequested = sdkProgress = 0;
    sdkTrack.clear();
    sdkExpected.clear();
    sdkPaused = false;
    if (remote)
        running = false;
}
void shutdownSDK() {
    sdkResetMotion();
    sdkOfflineSince = 0;
    sdkHidden = false;
    sdkLastPlay = {};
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
    sdkInfo(msg);
    if (remote)
        running = false;
    tell(msg);
}
void startSDK(bool windowed = false) {
    if (!useSDK || engine || !online || !streamPermission)
        return;
    try {
        launchBrowser(rVolume, false, windowed);
        sdkHidden = !windowed;
        sdkInfo(L"Подключаю Spotify к этому компьютеру…");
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
    if (action == "play" && body.is_null() && sdkTrack.empty() && current.cloud()) {
        body = {{"uris", J::array({utf(current.id)})}, {"position_ms", max(0, positionMs.load())}};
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
    bool hasTrack = !sdkTrack.empty();
    if (action == "play" || action == "next" || action == "previous") {
        ++playSerial;
        remote = true;
        sdkPaused = false;
        if (!engine->windowed)
            sdkGesture = false;
        sdkRequested = GetTickCount64();
        sdkProgress = 0;
        sdkPos = -1;
        running = false;
        sdkExpected.clear();
        if (action == "play" && !body.is_null()) {
            sdkTrack.clear();
            sdkExpected = wide(firstUri(body));
            sdkLastPlay = body;
        }
        sdkInfo(L"Жду подтверждения воспроизведения от Spotify…");
    } else if (action == "pause") {
        ++playSerial;
        sdkRequested = sdkProgress = 0;
        running = false;
        sdkPaused = true;
        if (!sdkHidden || sdkGesture)
            sdkShow(false);
        sdkInfo(L"На паузе");
    }
    if (hasTrack && (action == "pause" || (action == "play" && body.is_null()) || action == "next" ||
                     action == "previous" || action.starts_with("seek?position_ms="))) {
        engine->enqueue(action == "play" ? "resume" : action);
        return;
    }
    auto serial = playSerial.load();
    call(
        playbackPath(action, sdkDevice), verb, body,
        [launch, serial](J) {
            if (launch == engine && serial == playSerial)
                nextPoll = GetTickCount64() + 1250;
        },
        [launch, serial, action](W err) {
            if (launch != engine || serial != playSerial)
                return;
            if (action == "play" || action == "next" || action == "previous") {
                sdkResetMotion();
                sdkInfo(err);
            }
            if (err.starts_with(L"Выбери активное"))
                sdkFail(L"Spotify потерял аудиомодуль. Нажми воспроизведение ещё раз.");
            else {
                nextPoll = GetTickCount64() + 1100;
                tell(err);
            }
        });
}
void recoverSDK(ULONGLONG now) {
    if (!engine || !useSDK)
        return;
    const bool windowed = engine->windowed;
    const bool resume = remote && !sdkPaused && (running || sdkRequested || sdkWaiting);
    W uri = current.id;
    if (!sdkTrack.empty() && !uri.ends_with(L":" + sdkTrack))
        uri = (uri.starts_with(L"spotify:episode:") ? L"spotify:episode:" : L"spotify:track:") + sdkTrack;
    J pending = sdkWaiting ? sdkPending : resumeBody(sdkLastPlay, uri, positionMs.load());
    shutdownSDK();
    if (!resume || !online || !streamPermission || windowed) {
        sdkInfo(L"Звук отключён. Нажми воспроизведение для запуска.");
        return;
    }
    while (!sdkRestarts.empty() && now - sdkRestarts.front() > 120000)
        sdkRestarts.pop_front();
    if (sdkRestarts.size() >= 2) {
        sdkFail(L"Не удаётся восстановить звук. Проверь сеть и нажми воспроизведение.");
        return;
    }
    sdkRestarts.push_back(now);
    sdkPending = move(pending);
    sdkWaiting = true;
    if (!testing)
        startSDK();
    if (sdkWaiting)
        sdkInfo(L"Восстанавливаю воспроизведение…");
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
        sdkOfflineSince = 0;
        sdkDevice = wide(id);
        device = L"Spotiblood";
        chosen = sdkDevice;
        sdkInfo(L"Готово. Этот компьютер подключён к Spotify.");
        if (!sdkWaiting && !engine->windowed)
            sdkShow(false);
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
        if (remote)
            running = false;
        sdkShow(true);
        sdkInfo(engine->windowed ? L"Нажми «Включить звук» в окне плеера"
                                 : L"Нужно разрешение. Открой «Настройки» → «Запуск с окном».");
        tell(sdkStatus);
        return;
    }
    if (path == "activated") {
        sdkGesture = false;
        if (remote) {
            sdkRequested = GetTickCount64();
            sdkPaused = false;
            if (!sdkLastPlay.is_null() && (sdkTrack.empty() || sdkPos == 0))
                sdkCommand("play", L"PUT", sdkLastPlay);
        }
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
        if (!sdkOfflineSince)
            sdkOfflineSince = GetTickCount64();
        sdkInfo(L"Восстанавливаю соединение со Spotify…");
        return;
    }
    if (path == "playback") {
        sdkResetMotion();
        sdkInfo(L"Spotify не смог воспроизвести трек. Выбери другой или повтори запуск.");
        tell(sdkStatus);
        if (!sdkHidden || sdkGesture)
            sdkShow(false);
        return;
    }
    if (path.starts_with("control-error/")) {
        S action = path.substr(14);
        if (action == "pause" || action == "resume" || action == "next" || action == "previous") {
            if (action == "resume")
                action = "play";
            call(playbackPath(action, sdkDevice), action == "next" || action == "previous" ? L"POST" : L"PUT");
        } else
            tell(L"Не удалось перемотать трек");
        return;
    }
    if (!remote || sdkDevice.empty())
        return;
    if (path == "idle") {
        if (!sdkRequested) {
            sdkResetMotion();
            sdkInfo(L"Этот компьютер ждёт воспроизведения.");
        }
        return;
    }
    if (path.starts_with("state/")) {
        replace(path.begin(), path.end(), '/', ' ');
        istringstream input(path);
        S type, id;
        int phase, ms, len;
        if (!(input >> type >> id >> phase >> ms >> len) || phase < 0 || phase > 2 || len <= 0 || ms < 0 ||
            ms > len)
            return;
        W key = wide(id);
        auto matches = [&](const W &uri) {
            return uri == L"spotify:track:" + key || uri == L"spotify:episode:" + key;
        };
        if (!sdkExpected.empty() && !matches(sdkExpected))
            return;
        const auto now = GetTickCount64();
        sdkOfflineSince = 0;
        bool same = sdkTrack == key;
        if (!same) {
            sdkTrack = key;
            sdkPos = -1;
            sdkProgress = 0;
            running = false;
            if (!matches(current.id))
                nextPoll = now + 450;
        }
        if (phase == 1 && sdkPos >= 0 && ms > sdkPos && !sdkPaused) {
            sdkProgress = now;
            sdkRequested = 0;
            sdkExpected.clear();
            running = true;
            if (!sdkHidden || sdkGesture)
                sdkShow(false);
            sdkInfo(L"Играет на этом компьютере.");
        } else if (phase != 1 || sdkPaused) {
            running = false;
            sdkProgress = 0;
            if (phase == 0 && !sdkRequested)
                sdkInfo(L"На паузе");
            if (phase == 2 && !sdkRequested && !sdkPaused)
                sdkRequested = now;
        }
        sdkPos = ms;
        lengthMs = len;
        positionMs = ms;
        refresh();
    }
}
void sdkTick(ULONGLONG now) {
    if (!engine || engine->diagnostic)
        return;
    if ((engine->process && WaitForSingleObject(engine->process, 0) == WAIT_OBJECT_0) ||
        (sdkOfflineSince && now >= sdkOfflineSince + 9000) ||
        (!sdkDevice.empty() && now >= engine->lastContact.load() + 25000)) {
        recoverSDK(now);
        return;
    }
    if (sdkDevice.empty() && now > engine->since + 40000) {
        sdkFail(L"Spotify долго не отвечает. Проверь сеть и попробуй ещё раз.");
        return;
    }
    if (remote && running && sdkProgress && now >= sdkProgress + 4000) {
        running = false;
        sdkProgress = 0;
        sdkRequested = now;
        sdkInfo(L"Воспроизведение остановилось. Жду ответа плеера…");
    }
    if (remote && !sdkGesture && sdkRequested && now >= sdkRequested + 8500) {
        running = false;
        sdkShow(true);
        sdkInfo(engine->windowed ? L"Звук не запустился. Нажми «Включить звук» в окне плеера."
                                 : L"Звук задерживается. Попробуй «Настройки» → «Запуск с окном».");
        tell(sdkStatus);
    }
}
