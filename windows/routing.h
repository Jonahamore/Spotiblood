#pragma once
// Soloist is the default local output. Never fall back to the last active
// Connect device if the local engine is missing, unpaired or still starting.
Worker &soloWorker = *new Worker;
J delayedPlay;
bool hasDelayedPlay = false;
atomic<unsigned> playSerial = 0;
void command(S action, W verb = L"PUT", J body = {});
void shutdownSDK();
void selectOutput(bool pc) {
    cancelMix();
    shutdownSDK();
    useSDK = false;
    preferPC = pc;
    showSetup = false;
    chosen.clear();
    device.clear();
    hasDelayedPlay = false;
    delayedPlay = {};
    ++playSerial;
    if (remote) {
        current = {};
        positionMs = lengthMs = 0;
        running = remote = false;
    }
    nextPoll = 0;
    refresh();
}
void runOnPC(bool setup) {
    selectOutput(true);
    startSolo(setup);
    autoSolo = soloProcess && !setup;
    save();
}
void discoverSolo() {
    auto installed = root / L"Soloist" / L"soloist.exe";
    error_code ec;
    if (!fs::is_regular_file(soloPath, ec))
        soloPath = fs::is_regular_file(installed, ec) ? installed.wstring() : W{};
    if (!preferPC || soloProcess)
        return;
    if (!soloPath.empty()) {
        soloStatus = L"Soloist запустится при первом треке. Для первой настройки нужен ключ.";
        if (autoSolo)
            startSolo(false);
    }
    showSetup = soloPath.empty() || (autoSolo && !soloProcess);
}
// The local snapshot is authoritative for the audio clock. Web API polling
// supplies album art and metadata, and may still describe a previous device.
void soloClock(const J &snapshot) {
    if (!preferPC || !remote || hasDelayedPlay || !snapshot.is_object())
        return;
    auto uri = field(get(snapshot, "item"), "uri");
    bool active = get(snapshot, "is_active") == true;
    bool wasRunning = running;
    if (!active || (!uri.empty() && current.id != uri)) {
        running = false;
        if (active && nextPoll <= GetTickCount64() + 60000)
            nextPoll = 0;
        if (wasRunning)
            refresh();
        return;
    }
    auto &pos = get(snapshot, "position");
    if (get(pos, "position_ms").is_number() && !uri.empty()) {
        positionMs = max(0, num(pos, "position_ms"));
        lastTick = GetTickCount64();
    }
    running = !uri.empty() && str(snapshot, "status") == "playing";
    if (running != wasRunning || !running)
        refresh();
}
void soloTick(ULONGLONG now) {
    if (!soloProcess)
        return;
    if (WaitForSingleObject(soloProcess, 0) == WAIT_OBJECT_0) {
        DWORD code = 0;
        GetExitCodeProcess(soloProcess, &code);
        bool setup = soloSetup;
        stopSolo();
        if (!code && setup) {
            runOnPC(false);
            return;
        }
        autoSolo = false;
        if (preferPC) {
            selectOutput(true);
            showSetup = true;
        }
        if (code == 10)
            soloMessage(SoloState::Failed, L"Версия устарела. Скачай новую сборку Soloist и выбери файл.");
        else
            soloMessage(SoloState::Failed, setup ? L"Ключ не сохранён. Повтори ввод в окне Soloist."
                                                 : L"Плеер остановлен. Проверь ключ Soloist и повтори запуск.");
        if (preferPC && online) {
            showSetup = false;
            if (page.page != Settings)
                go({Settings});
        }
        tell(soloStatus);
        save();
        return;
    }
    if (soloSetup || soloBusy || now < soloProbeAt)
        return;
    soloBusy = true;
    unsigned rev = soloEpoch.load();
    unsigned serial = playSerial;
    soloWorker.push([rev, serial] {
        J snapshot;
        int state = -1;
        try {
            SoloSocket ws;
            if (ws.logged)
                snapshot = ws.snapshot();
            state = ws.logged ? 1 : 0;
        } catch (...) {
        }
        post([state, rev, serial, snapshot = move(snapshot)] {
            if (rev != soloEpoch)
                return;
            soloBusy = false;
            auto now = GetTickCount64();
            soloProbeAt = now + (state == 1 ? (preferPC && remote ? 3000 : 20000) : 1500);
            if (state == 1) {
                if (serial == playSerial)
                    soloClock(snapshot);
                if (soloState != SoloState::Ready) {
                    soloMessage(SoloState::Ready, L"Плеер подключён. Приложение Spotify можно закрыть.");
                    if (preferPC) {
                        nextPoll = 0;
                        if (page.page == Devices && online)
                            loadView();
                    }
                    if (preferPC && hasDelayedPlay) {
                        auto body = move(delayedPlay);
                        hasDelayedPlay = false;
                        command("play", L"PUT", move(body));
                    }
                }
            } else if (state == 0) {
                if (soloState == SoloState::Starting && now - soloStarted < 5500)
                    return; // Give the saved Connect session time to restore.
                if (preferPC)
                    running = false;
                if (soloState != SoloState::Pair) {
                    soloMessage(SoloState::Pair,
                                L"Открой Spotify на ПК или телефоне и выбери «Spotiblood PC» в устройствах.");
                    if (preferPC && page.page != Settings)
                        go({Settings});
                }
            } else if (now - soloStarted > 15000) {
                if (preferPC)
                    running = false;
                soloMessage(SoloState::Failed, L"Нет связи с плеером. Перезапусти Soloist.");
            }
        });
    });
}
void pcCommand(S action, J body) {
    if (soloState != SoloState::Ready) {
        if (action == "play" && soloProcess && !soloSetup &&
            (soloState == SoloState::Starting || soloState == SoloState::Pair)) {
            delayedPlay = move(body);
            hasDelayedPlay = true;
            running = false;
            if (soloState == SoloState::Starting)
                return;
        } else if (action == "pause") {
            hasDelayedPlay = false;
            return;
        }
        if (remote)
            running = false;
        if (page.page != Settings)
            go({Settings});
        tell(soloProcess ? soloStatus : L"Подключи звук на этом ПК в настройках");
        return;
    }
    if (action == "play" && !body.is_null()) {
        ++playSerial;
        nextPoll = GetTickCount64() + 5000;
    }
    const unsigned rev = soloEpoch.load(), serial = playSerial;
    const W id = chosen;
    if (action == "play" && remote) {
        running = true;
        lastTick = GetTickCount64();
    }
    // Only the web worker touches the OAuth session. The preferred device is
    // resolved explicitly. Multi-track and album context go through Web API.
    web.push([=] {
        if (rev != soloEpoch || serial != playSerial)
            return;
        try {
            SoloSocket ws;
            if (!ws.logged)
                throw W(L"Выбери «Spotiblood PC» в устройствах Spotify");
            W target = id;
            if (action == "play" && !body.is_null()) {
                if (!ws.active)
                    ws.sendCommand("activate");
                if (target.empty()) {
                    try {
                        // Activation can precede the device listing by a few hundred ms.
                        for (int attempt = 0; attempt < 3 && rev == soloEpoch && serial == playSerial;
                             ++attempt) {
                            if (attempt)
                                Sleep(350);
                            target = pcDevice(spotify.api("me/player/devices"));
                            if (!target.empty())
                                break;
                        }
                    } catch (...) {
                        target.clear();
                    }
                }
                bool submitted = false;
                if (!target.empty() && rev == soloEpoch && serial == playSerial) {
                    try {
                        spotify.api(playbackPath(action, target), L"PUT", body);
                        submitted = true;
                    } catch (W e) {
                        if (!e.starts_with(L"Выбери активное устройство") &&
                            !e.starts_with(L"Spotify запретил") && !e.starts_with(L"Запрос отклонён") &&
                            !e.starts_with(L"Лимит"))
                            throw;
                        target.clear();
                    }
                }
                if (!submitted && rev == soloEpoch && serial == playSerial)
                    singlePlay(ws, body);
            } else {
                if (action == "play" && !ws.active)
                    ws.sendCommand("activate");
                soloControl(ws, action);
            }
            post([rev, serial, target] {
                if (rev != soloEpoch || serial != playSerial || !preferPC)
                    return;
                chosen = target;
                device = soloName;
                soloProbeAt = GetTickCount64() + 1200;
                nextPoll = GetTickCount64() + 900;
                refresh();
            });
        } catch (...) {
            W msg = L"Не удалось передать команду Soloist";
            try {
                throw;
            } catch (W e) {
                msg = e;
            } catch (...) {
            }
            post([rev, serial, msg] {
                if (rev != soloEpoch || serial != playSerial || !preferPC)
                    return;
                soloProbeAt = 0;
                nextPoll = 0;
                if (remote)
                    running = false;
                tell(msg);
            });
        }
    });
}
