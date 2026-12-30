#pragma once
// Soloist playback is opt-in and stays pinned. Never fall back to the last active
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
    if (useSDK) {
        preferPC = false;
        autoSolo = false;
        showSetup = false;
        return;
    }
    auto installed = root / L"Soloist" / L"soloist.exe";
    if (soloPath.empty() && fs::is_regular_file(installed)) {
        soloPath = installed.wstring();
        preferPC = true;
        showSetup = true;
    }
    if (preferPC && !autoSolo)
        showSetup = true;
    if (autoSolo && !soloPath.empty()) {
        startSolo(false);
        if (!soloProcess)
            showSetup = true;
    }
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
        tell(soloStatus);
        save();
        return;
    }
    if (soloSetup || soloBusy || now < soloProbeAt)
        return;
    soloBusy = true;
    unsigned rev = soloEpoch.load();
    soloWorker.push([rev] {
        int state = -1;
        try {
            SoloSocket ws;
            state = ws.logged ? 1 : 0;
        } catch (...) {
        }
        post([state, rev] {
            if (rev != soloEpoch)
                return;
            soloBusy = false;
            auto now = GetTickCount64();
            soloProbeAt = now + (state == 1 ? 45000 : state == 0 ? 2700 : 1500);
            if (state == 1) {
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
                if (soloState != SoloState::Pair)
                    soloMessage(SoloState::Pair,
                                L"В Spotify на телефоне выбери устройство Spotiblood. Нужна одна сеть Wi-Fi.");
            } else if (now - soloStarted > 15000) {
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
                throw W(L"Сначала выбери Spotiblood на телефоне");
            W target = id;
            if (action == "play" && !body.is_null()) {
                if (!ws.active)
                    ws.sendCommand("activate");
                if (target.empty()) {
                    try {
                        target = pcDevice(spotify.api("me/player/devices"));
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
                device = L"Spotiblood";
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
