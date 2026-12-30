#pragma once
enum Page {
    Home,
    Liked,
    Recent,
    Queue,
    Settings,
    Devices,
    Search,
    Playlists,
    Albums,
    Artists,
    Shows,
    Collection,
    Now,
    Login,
};
const W labels[] = {L"Главная",       L"Любимые треки",     L"Недавние", L"Очередь",
                    L"Настройки",     L"Устройства",        L"Поиск",    L"Плейлисты",
                    L"Альбомы",       L"Исполнители",       L"Подкасты", L"",
                    L"Сейчас играет", L"Подключить Spotify"};
struct Place {
    Page page = Home;
    Item item;
    W query;
};
Place page;
vector<Place> history, future;
float scroll = 0, sideScroll = 0, endScroll = 0, sideEnd = 0;
W query, profile, device, chosen, clientId;
bool closeToTray = true, smartMix = true, mixBusy = false;
W mixStyle;
atomic<unsigned> mixTicket = 0;
void cancelMix() {
    ++mixTicket;
    mixBusy = false;
}
bool useSDK = false, streamPermission = false, configureId = false;
bool hasClient() {
    return clientId.size() == 32 &&
           all_of(clientId.begin(), clientId.end(), [](wchar_t c) { return iswxdigit(c); });
}
bool simpleLogin() {
    return hasClient() && !configureId;
}
void signIn();
bool online = false, waiting = false, remote = false, running = false, fetching = false, loading = false,
     autoSolo = false;
int rVolume = 60, rRepeat = 0, lastVol = 65, seq = 0, account = 0, mode = 0;
bool rShuffle = false;
S more;
W problem;
Item current;
List rows, remoteLists, remoteRecent, devices, mixResults;
set<W> likedCloud;
ULONGLONG nextPoll = 0, lastTick = 0;
void loadView();
void animatePage();
void go(Place p, bool record = true);
void setupInput(W text, bool focus);
void save() {
    J data = {{"client", utf(clientId)},
              {"solo", utf(soloPath)},
              {"sdk", useSDK},
              {"audioMode", useSDK     ? "browser"
                            : preferPC ? "soloist"
                                       : "connect"},
              {"closeToTray", closeToTray},
              {"smartMix", smartMix},
              {"mixStyle", utf(mixStyle)},
              {"pc", preferPC},
              {"auto", autoSolo}};
    writeFile(root / L"settings.json", data.dump(-1, ' ', false, J::error_handler_t::replace));
}
void restore() {
    // Read only the connection and player preferences from older versions.
    J j = loadJson(root / (fs::exists(root / L"settings.json") ? L"settings.json" : L"state.json"));
    if (!j.is_object())
        return;
    try {
        clientId = field(j, "client");
        soloPath = field(j, "solo");
        closeToTray = j.value("closeToTray", true);
        smartMix = j.value("smartMix", true);
        mixStyle = field(j, "mixStyle");
        // Older builds enabled the browser implicitly. Only a new, explicit
        // selection can start it, including after a login or an SDK failure.
        auto mode = str(j, "audioMode");
        useSDK = mode == "browser";
        preferPC = !useSDK && mode != "connect";
        if (mode.empty() && get(j, "sdk") == false && get(j, "pc") == false)
            preferPC = false; // Respect an existing external Connect device selection.
        autoSolo = preferPC && j.value("auto", false);
    } catch (...) {
        tell(L"Часть настроек не удалось прочитать");
    }
}
void selectOutput(bool pc);
void pickSoloist() {
    ComPtr<IFileOpenDialog> dlg;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dlg))))
        return;
    dlg->SetOptions(FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST);
    COMDLG_FILTERSPEC spec = {L"Spotify Soloist", L"soloist.exe"};
    dlg->SetFileTypes(1, &spec);
    dlg->SetTitle(spec.pszName);
    if (FAILED(dlg->Show(wnd)))
        return;
    ComPtr<IShellItem> item;
    PWSTR p = nullptr;
    if (FAILED(dlg->GetResult(&item)) || FAILED(item->GetDisplayName(SIGDN_FILESYSPATH, &p)))
        return;
    W path = p;
    CoTaskMemFree(p);
    if (lower(fs::path(path).filename().wstring()) != L"soloist.exe") {
        tell(L"Выбери официальный soloist.exe");
        return;
    }
    if (!signedSoloist(path)) {
        tell(L"У файла нет проверенной подписи Spotify AB");
        return;
    }
    selectOutput(true);
    stopSolo();
    soloPath = path;
    showSetup = false;
    soloStatus = L"Плеер найден. Введи ключ или запусти с сохранённым ключом.";
    autoSolo = false;
    save();
    refresh();
}
using Callback = function<void(J)>;
void call(S path, W verb = L"GET", J body = {}, Callback done = {}, function<void(W)> fail = {}) {
    int session = account;
    web.push([=] {
        try {
            J data = spotify.api(path, verb, body);
            post([=, j = move(data)]() mutable {
                if (session == account && done)
                    done(move(j));
            });
        } catch (...) {
            W msg = L"Не удалось обработать ответ Spotify";
            try {
                throw;
            } catch (W s) {
                msg = s;
            } catch (...) {
            }
            post([=] {
                if (session != account)
                    return;
                if (fail)
                    fail(msg);
                else
                    tell(msg);
            });
        }
    });
}
#include "routing.h"
#include "sdk-routing.h"
void poll() {
    if (useSDK && (!engine || sdkDevice.empty() || sdkWaiting)) {
        nextPoll = GetTickCount64() + 2000;
        return;
    }
    if (preferPC && soloState != SoloState::Ready) {
        nextPoll = GetTickCount64() + 2000;
        return;
    }
    auto serial = playSerial.load();
    if (!online || fetching)
        return;
    fetching = true;
    nextPoll = GetTickCount64() + 30000;
    call(
        "me/player?additional_types=track%2Cepisode", L"GET", {},
        [serial](J j) {
            fetching = false;
            if (serial != playSerial)
                return;
            auto &d = get(j, "device");
            if (useSDK && (!engine || field(d, "id") != sdkDevice)) {
                nextPoll = GetTickCount64() + 16000;
                return;
            }
            if (preferPC && (field(d, "name") != soloName || (!chosen.empty() && field(d, "id") != chosen))) {
                if (remote)
                    running = false;
                nextPoll = GetTickCount64() + 15000;
                refresh();
                return;
            }
            device = field(d, "name");
            if (!field(d, "id").empty())
                chosen = field(d, "id");
            if (!useSDK)
                rVolume = clamp(num(d, "volume_percent"), 0, 100);
            bool playing = j.is_object() && j.value("is_playing", false);
            if ((remote || current.id.empty()) && get(j, "item").is_object()) {
                remote = true;
                auto item = parseItem(get(j, "item"));
                if (!item.song()) {
                    if (!useSDK) {
                        current = {};
                        remote = running = false;
                        positionMs = lengthMs = 0;
                        refresh();
                    }
                    return;
                }
                if (!useSDK) {
                    current = move(item);
                    lengthMs = current.ms;
                    positionMs = num(j, "progress_ms");
                    running = playing;
                    lastTick = GetTickCount64();
                } else if (!sdkTrack.empty() && (item.id == L"spotify:track:" + sdkTrack ||
                                                 item.id == L"spotify:episode:" + sdkTrack))
                    current = move(item);
                rShuffle = j.value("shuffle_state", false);
                rRepeat = str(j, "repeat_state") == "track" ? 2 : str(j, "repeat_state") == "context" ? 1 : 0;
            } else if (!useSDK && remote && !playing)
                running = false;
            nextPoll = GetTickCount64() + (running ? 16000 : 60000);
            refresh();
        },
        [](W s) {
            fetching = false;
            nextPoll = GetTickCount64() + 90000;
            tell(s);
        });
}
void command(S action, W verb, J body) {
    if (useSDK) {
        sdkCommand(action, verb, move(body));
        return;
    }
    if (preferPC) {
        pcCommand(action, move(body));
        return;
    }
    S path = playbackPath(action, chosen);
    call(
        path, verb, move(body), [](J) { nextPoll = GetTickCount64() + 650; },
        [](W msg) {
            nextPoll = GetTickCount64() + 600;
            tell(msg);
        });
}
void syncLists() {
    call("me/playlists?limit=50", L"GET", {}, [](J j) {
        remoteLists = parseList(get(j, "items"));
        refresh();
    });
}
void connected() {
    online = true;
    waiting = false;
    profile = L"Spotify";
    if (page.page == Login) {
        history.clear();
        future.clear();
        go({Home}, false);
    } else
        loadView();
    call("me", L"GET", {}, [](J j) {
        if (field(j, "display_name").size())
            profile = field(j, "display_name");
        refresh();
    });
    if (useSDK) {
        if (!streamPermission) {
            sdkWaiting = false;
            tell(L"Для звука нажми «Войти для звука» и подтверди доступ.");
        } else if (sdkWaiting)
            startSDK();
    }
    if (showSetup) {
        showSetup = false;
        go({Settings});
    }
    syncLists();
    poll();
    call("me/player/recently-played?limit=20", L"GET", {}, [](J j) {
        remoteRecent.clear();
        for (auto &t : parseList(get(j, "items")))
            uniqueAdd(remoteRecent, t);
        refresh();
    });
}
void signIn() {
    if (waiting) {
        ++authId;
        sdkWaiting = false;
        sdkPending = {};
        waiting = false;
        refresh();
        return;
    }
    if (clientId.size() != 32 ||
        !all_of(clientId.begin(), clientId.end(), [](wchar_t c) { return iswxdigit(c); })) {
        tell(L"Вставь Client ID из 32 символов, без пробелов");
        return;
    }
    save();
    int id = ++authId;
    waiting = true;
    refresh();
    auto client = utf(clientId);
    web.push([=] {
        try {
            auto key = nonce(), code = waitCode(client, key, id);
            if (id != authId)
                return;
            Spotify replacement;
            replacement.client = client;
            replacement.exchange("grant_type=authorization_code&code=" + encode(code) +
                                     "&code_verifier=" + encode(key) + "&redirect_uri=" + encode(redirect),
                                 false);
            if (id != authId)
                return;
            spotify = move(replacement);
            spotify.saveSession();
            post([id, allowed = spotify.canStream] {
                if (id == authId) {
                    configureId = false;
                    streamPermission = allowed;
                    connected();
                }
            });
        } catch (...) {
            post([id] {
                if (id == authId) {
                    waiting = false;
                    sdkWaiting = false;
                    refresh();
                }
            });
            if (id == authId)
                throw;
        }
    });
}
void logout() {
    if (soloProcess)
        stopSolo();
    autoSolo = false;
    selectOutput(true);
    streamPermission = false;
    configureId = false;
    save();
    ++account;
    ++authId;
    online = waiting = fetching = false;
    profile.clear();
    chosen.clear();
    device.clear();
    remoteLists.clear();
    remoteRecent.clear();
    mixResults.clear();
    devices.clear();
    likedCloud.clear();
    if (remote) {
        current = {};
        remote = running = false;
        positionMs = lengthMs = 0;
    }
    DeleteFileW((root / L"session.bin").c_str());
    web.push([] {
        spotify = {};
        DeleteFileW((root / L"session.bin").c_str());
    });
    history.clear();
    future.clear();
    go({Home}, false);
    tell(L"Сессия Web API удалена");
}
void fetchRows(S path) {
    int id = seq;
    loading = true;
    problem.clear();
    refresh();
    call(
        path, L"GET", {},
        [=](J j) {
            if (seq != id)
                return;
            loading = false;
            more.clear();
            if (page.page == Devices) {
                devices.clear();
                for (auto &d : get(j, "devices"))
                    if (!str(d, "id").empty())
                        devices.push_back({field(d, "id"), field(d, "name"), field(d, "type"),
                                           d.value("is_active", false) ? L"Активно" : L""});
                refresh();
                return;
            }
            auto append = [](List v) {
                for (auto &t : v) {
                    if (!t.cloud())
                        continue;
                    if (page.page == Liked || page.page == Albums)
                        likedCloud.insert(t.id);
                    if (page.page == Collection) {
                        if (t.pic.empty())
                            t.pic = page.item.pic;
                        if (t.album.empty() && page.item.id.starts_with(L"spotify:album:"))
                            t.album = page.item.name;
                    }
                    rows.push_back(move(t));
                }
            };
            if (page.page == Search) {
                if (j.contains("uri"))
                    append({parseItem(j)});
                else
                    for (auto k : {"tracks", "artists", "albums", "playlists", "shows", "episodes"})
                        append(parseList(get(get(j, k), "items")));
            } else if (page.page == Queue)
                append(parseList(get(j, "queue")));
            else {
                const J &data = page.page == Artists ? get(j, "artists") : j;
                append(parseList(get(data, "items")));
                S url = str(data, "next"), prefix = "https://api.spotify.com/v1/";
                if (url.starts_with(prefix))
                    more = url.substr(prefix.size());
            }
            refresh();
        },
        [id](W s) {
            if (seq == id) {
                loading = false;
                problem = s;
                refresh();
            }
        });
}
void loadView() {
    seq++;
    rows.clear();
    loading = false;
    problem.clear();
    more.clear();
    S path;
    switch (page.page) {
    case Liked:
        path = "me/tracks?limit=50";
        break;
    case Recent:
        path = "me/player/recently-played?limit=50";
        break;
    case Queue:
        path = "me/player/queue";
        break;
    case Playlists:
        path = "me/playlists?limit=50";
        break;
    case Albums:
        path = "me/albums?limit=50";
        break;
    case Artists:
        path = "me/following?type=artist&limit=50";
        break;
    case Shows:
        path = "me/shows?limit=50";
        break;

    case Devices:
        path = "me/player/devices";
        break;
    case Collection: {
        auto id = page.item.id;
        auto key = tail(id);
        if (id.starts_with(L"spotify:artist:"))
            path = "artists/" + key + "/albums?limit=50";
        if (id.starts_with(L"spotify:playlist:"))
            path = "playlists/" + key + "/items?limit=50";
        if (id.starts_with(L"spotify:album:"))
            path = "albums/" + key + "/tracks?limit=50";
        if (id.starts_with(L"spotify:show:"))
            path = "shows/" + key + "/episodes?limit=50";
        break;
    }
    case Search: {
        W q = lower(page.query);
        if (q.empty())
            break;
        const S types[] = {"track,artist,album,playlist,show,episode",
                           "track",
                           "artist",
                           "album",
                           "playlist",
                           "show",
                           "episode"};
        path = spotifyResource(page.query);
        if (path.empty())
            path = "search?q=" + enc(page.query) + "&type=" + encode(types[mode]) + "&limit=10";
        break;
    }
    default:
        break;
    }
    if (!path.empty() && online)
        fetchRows(path);
    refresh();
}
void go(Place p, bool record) {
    if (record) {
        history.push_back(page);
        if (history.size() > 60)
            history.erase(history.begin());
        future.clear();
    }
    if (page.page != p.page || page.item.id != p.item.id)
        animatePage();
    page = p;
    scroll = 0;
    query = p.query;
    if (p.page == Login)
        configureId = !hasClient();
    setupInput(p.page == Login ? (simpleLogin() ? L"" : clientId) : query,
               p.page == Search || (p.page == Login && !simpleLogin()));
    loadView();
}
void travel(bool forward) {
    auto &from = forward ? future : history;
    if (from.empty())
        return;
    (forward ? history : future).push_back(page);
    auto p = from.back();
    from.pop_back();
    go(p, false);
}
bool playing() {
    return remote && running;
}
// SDK messages already in transit may contain the old playhead.
ULONGLONG rewindUntil = 0;
W rewindTrack;
void seekTo(int ms) {
    if (!remote || current.id.empty())
        return;
    rewindUntil = 0;
    ms = clamp(ms, 0, max(0, lengthMs.load() - 1));
    command("seek?position_ms=" + to_string(ms));
    positionMs = ms;
    lastTick = GetTickCount64();
    refresh();
}
void skip(int dir) {
    cancelMix();
    if (!remote) {
        tell(L"Сначала выбери трек в Spotify");
        return;
    }
    auto now = GetTickCount64();
    W track = useSDK && !sdkTrack.empty() ? sdkTrack : current.id;
    if (dir < 0 && positionMs >= 3000 && !current.id.empty() && !(rewindTrack == track && now < rewindUntil)) {
        seekTo(0);
        rewindUntil = now + 1500;
        rewindTrack = move(track);
        return;
    }
    rewindUntil = 0;
    command(dir > 0 ? "next" : "previous", L"POST");
}
#include "mix.h"
void playRows(const List &v, int i) {
    cancelMix();
    if (i < 0 || i >= (int)v.size())
        return;
    Item t = v[i];
    if (!t.cloud())
        return;
    if (!t.song()) {
        go({Collection, t});
        return;
    }
    if (!online) {
        loginClick();
        return;
    }
    if (preferPC && !soloProcess) {
        if (!soloPath.empty())
            runOnPC(false);
        if (!soloProcess) {
            go({Settings});
            tell(soloPath.empty() ? L"Выбери Spotify Soloist в настройках звука" : soloStatus);
            return;
        }
    }
    if (smartMix && &v == &rows && page.page == Search && t.id.starts_with(L"spotify:track:") &&
        !t.by.empty()) {
        beginMix(t);
        return;
    }
    J body;
    J uris = J::array();
    if (&v == &rows && page.page == Collection &&
        (page.item.id.starts_with(L"spotify:album:") || page.item.id.starts_with(L"spotify:playlist:"))) {
        body = {{"context_uri", utf(page.item.id)}, {"offset", {{"uri", utf(t.id)}}}};
    } else {
        for (int n = i; n < (int)v.size() && uris.size() < 80; n++)
            if (v[n].cloud() && v[n].song())
                uris.push_back(utf(v[n].id));
        body = {{"uris", uris}};
    }
    remote = true;
    running = !useSDK;
    current = t;
    positionMs = 0;
    lengthMs = t.ms;
    lastTick = GetTickCount64();
    command("play", L"PUT", body);
    refresh();
}
void toggle() {
    if (mixBusy) {
        cancelMix();
        tell(L"Подбор отменён");
        return;
    }
    if (preferPC && hasDelayedPlay) {
        hasDelayedPlay = false;
        delayedPlay = {};
        running = false;
        tell(L"Запуск трека отменён");
        return;
    }
    if (useSDK && sdkWaiting) {
        sdkWaiting = false;
        sdkPending = {};
        running = false;
        tell(L"Запуск трека отменён");
        return;
    }
    if (current.id.empty()) {
        if (!rows.empty() && rows[0].song())
            playRows(rows, 0);
        else if (!online)
            loginClick();
        else if (!remoteRecent.empty())
            playRows(remoteRecent, 0);
        else
            go({Search});
        return;
    }
    if (useSDK)
        command((running || sdkRequested) ? "pause" : "play");
    else {
        running = !running;
        lastTick = GetTickCount64();
        command(running ? "play" : "pause");
    }
    refresh();
}
int vol() {
    return rVolume;
}
void setVol(int n, bool commit = true) {
    rVolume = clamp(n, 0, 100);
    if (commit && remote)
        command("volume?volume_percent=" + to_string(rVolume));
    refresh();
}
void mute() {
    if (vol()) {
        lastVol = vol();
        setVol(0);
    } else
        setVol(lastVol);
}
void shuffleMode() {
    if (!remote)
        return;
    rShuffle = !rShuffle;
    command(rShuffle ? "shuffle?state=true" : "shuffle?state=false");
    refresh();
}
void repeatMode() {
    if (!remote)
        return;
    rRepeat = (rRepeat + 1) % 3;
    command(S("repeat?state=") + (rRepeat == 1 ? "context" : rRepeat == 2 ? "track" : "off"));
    refresh();
}
bool liked(const Item &t) {
    return likedCloud.contains(t.id);
}
void like(Item t) {
    if (!online || !t.cloud())
        return;
    auto uri = enc(t.id);
    call("me/library/contains?uris=" + uri, L"GET", {}, [=](J j) {
        bool has = j.at(0).get<bool>();
        call("me/library?uris=" + uri, has ? L"DELETE" : L"PUT", {}, [=](J) {
            if (has)
                likedCloud.erase(t.id);
            else
                likedCloud.insert(t.id);
            tell(has ? L"Удалено из медиатеки" : L"Сохранено в медиатеке");
            if (page.page == Liked || page.page == Albums || page.page == Shows)
                loadView();
        });
    });
}
