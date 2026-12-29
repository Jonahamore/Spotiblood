#pragma once
enum Page {
    Home,
    Liked,
    Files,
    Recent,
    Queue,
    Equalizer,
    Settings,
    Devices,
    Search,
    Playlists,
    Albums,
    Artists,
    Shows,
    Collection,
    LocalList,
    Now,
    Login,
    Group
};
const W labels[] = {L"Главная",
                    L"Любимые треки",
                    L"На компьютере",
                    L"Недавние",
                    L"Очередь",
                    L"Эквалайзер",
                    L"Настройки",
                    L"Устройства",
                    L"Поиск",
                    L"Плейлисты",
                    L"Альбомы",
                    L"Исполнители",
                    L"Подкасты",
                    L"",
                    L"",
                    L"Сейчас играет",
                    L"Подключить Spotify",
                    L""};
struct Place {
    Page page = Home;
    Item item;
    W query;
};
Place page;
vector<Place> history, future;
float scroll = 0, sideScroll = 0, endScroll = 0, sideEnd = 0;
W query, profile, device, chosen, clientId;
bool closeToTray = true;
bool useSDK = true, streamPermission = false, advancedAudio = false, configureId = false;
bool hasClient() {
    return clientId.size() == 32 &&
           all_of(clientId.begin(), clientId.end(), [](wchar_t c) { return iswxdigit(c); });
}
bool simpleLogin() {
    return hasClient() && !configureId;
}
void signIn();
bool online = false, waiting = false, remote = false, running = false, fetching = false, loading = false,
     scanning = false, autoSolo = false;
int rVolume = 60, rRepeat = 0, lastVol = 65, seq = 0, account = 0, mode = 0;
bool rShuffle = false;
S more;
W problem;
Item current;
List files, likes, recent, rows, remoteLists, remoteRecent, devices;
map<W, List> playlists;
set<W> likedCloud;
ULONGLONG nextPoll = 0, lastTick = 0;
void loadView();
void go(Place p, bool record = true);
void setupInput(W text, bool focus);
void save() {
    J ps = J::array(), eq = J::array();
    for (auto &[k, v] : playlists)
        ps.push_back({utf(k), v});
    for (auto &g : gains)
        eq.push_back(g.load());
    J data = {{"likes", likes},
              {"recent", recent},
              {"lists", ps},
              {"volume", volume.load()},
              {"eq", eq},
              {"preset", preset},
              {"client", utf(clientId)},
              {"solo", utf(soloPath)},
              {"sdk", useSDK},
              {"closeToTray", closeToTray},
              {"pc", preferPC},
              {"auto", autoSolo}};
    writeFile(root / L"state.json", data.dump(-1, ' ', false, J::error_handler_t::replace));
}
void restore() {
    J j = loadJson(root / L"state.json");
    if (!j.is_object())
        return;
    try {
        likes = j.at("likes").get<List>();
        recent = j.at("recent").get<List>();
        for (auto &v : j.at("lists"))
            playlists[wide(v.at(0))] = v.at(1).get<List>();
        volume = clamp(num(j, "volume"), 0, 100);
        preset = num(j, "preset");
        if (preset >= 12)
            preset = -1;
        for (int i = 0; i < 11; i++)
            gains[i] = clamp(j.at("eq").at(i).get<float>(), -12.f, 12.f);
        clientId = field(j, "client");
        soloPath = field(j, "solo");
        closeToTray = j.value("closeToTray", true);
        autoSolo = j.value("auto", false);
        useSDK = j.value("sdk", !testing);
        preferPC = !useSDK && j.value("pc", autoSolo);
        if (useSDK)
            autoSolo = false;
    } catch (...) {
        tell(L"Часть настроек не удалось прочитать");
    }
}
void persistFiles() {
    storage.push([v = files] {
        writeFile(root / L"library.json", J(v).dump(-1, ' ', false, J::error_handler_t::replace));
    });
}
void importPaths(vector<W> paths) {
    if (scanning) {
        tell(L"Дождись окончания импорта");
        return;
    }
    scanning = true;
    tell(L"Читаю теги и обложки…");
    W into = page.page == LocalList ? page.item.name : W{};
    disk.push([paths, into] {
        List found;
        set<W> ids;
        auto add = [&](fs::path p) {
            if (playable(p) && ids.insert(lower(p.wstring())).second)
                found.push_back(localItem(p));
        };
        try {
            for (auto &p : paths) {
                error_code ec;
                if (fs::is_directory(p, ec)) {
                    for (fs::recursive_directory_iterator
                             it(p, fs::directory_options::skip_permission_denied, ec),
                         end;
                         it != end; it.increment(ec)) {
                        if (it->is_regular_file(ec))
                            add(it->path());
                    }
                } else if (fs::is_regular_file(p, ec))
                    add(p);
            }
        } catch (...) {
        }
        post([v = move(found), into]() mutable {
            scanning = false;
            set<W> ids;
            for (auto &t : files)
                ids.insert(lower(t.id));
            int n = 0;
            for (auto &t : v) {
                if (playlists.contains(into))
                    uniqueAdd(playlists[into], t);
                if (ids.insert(lower(t.id)).second) {
                    files.push_back(move(t));
                    n++;
                }
            }
            if (n)
                persistFiles();
            if (playlists.contains(into)) {
                save();
                go({LocalList, {L"list", into}});
                tell(L"Плейлист обновлён");
                return;
            }
            go({Files});
            tell(n ? L"Добавлено треков · " + to_wstring(n) : L"Новых аудиофайлов нет");
        });
    });
}
void pick(bool folder = true, bool solo = false) {
    ComPtr<IFileOpenDialog> dlg;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dlg))))
        return;
    dlg->SetOptions(FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST | (folder ? FOS_PICKFOLDERS : 0) |
                    (solo ? 0 : FOS_ALLOWMULTISELECT));
    COMDLG_FILTERSPEC spec = {solo ? L"Spotify Soloist" : L"Аудиофайлы",
                              solo ? L"soloist.exe" : L"*.mp3;*.m4a;*.aac;*.wav;*.flac;*.wma"};
    if (!folder)
        dlg->SetFileTypes(1, &spec);
    dlg->SetTitle(folder ? L"Добавить папку с музыкой" : spec.pszName);
    if (FAILED(dlg->Show(wnd)))
        return;
    ComPtr<IShellItemArray> a;
    if (FAILED(dlg->GetResults(&a)))
        return;
    DWORD n = 0;
    a->GetCount(&n);
    vector<W> paths;
    for (DWORD i = 0; i < n; i++) {
        ComPtr<IShellItem> s;
        PWSTR p = nullptr;
        if (SUCCEEDED(a->GetItemAt(i, &s)) && SUCCEEDED(s->GetDisplayName(SIGDN_FILESYSPATH, &p))) {
            paths.push_back(p);
            CoTaskMemFree(p);
        }
    }
    if (paths.empty())
        return;
    if (solo) {
        if (lower(fs::path(paths[0]).filename().wstring()) != L"soloist.exe") {
            tell(L"Выбери официальный soloist.exe");
            return;
        }
        if (!signedSoloist(paths[0])) {
            tell(L"У файла нет проверенной подписи Spotify AB");
            return;
        }
        stopBrowser();
        useSDK = false;
        stopSolo();
        soloPath = paths[0];
        preferPC = true;
        soloStatus = L"Плеер найден. Введи ключ или запусти с сохранённым ключом.";
        autoSolo = false;
        save();
        refresh();
    } else
        importPaths(paths);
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
    if (!online || fetching || (!remote && !current.id.empty() && !paused))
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
            if (preferPC && (str(d, "name") != "Spotiblood" || (!chosen.empty() && field(d, "id") != chosen))) {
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
    selectOutput(false);
    useSDK = true;
    streamPermission = false;
    advancedAudio = false;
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
bool cloudPage() {
    return page.page == Albums || page.page == Artists || page.page == Shows || page.page == Collection;
}
void loadView() {
    seq++;
    rows.clear();
    loading = false;
    problem.clear();
    more.clear();
    S path;
    switch (page.page) {
    case Files:
        rows = files;
        break;
    case Liked:
        rows = likes;
        path = "me/tracks?limit=50";
        break;
    case Recent:
        rows = recent;
        path = "me/player/recently-played?limit=50";
        break;
    case Queue:
        if (remote)
            path = "me/player/queue";
        else
            rows = line.rows();
        break;
    case LocalList:
        if (playlists.count(page.item.name))
            rows = playlists.at(page.item.name);
        break;
    case Playlists:
        for (auto &[k, v] : playlists)
            rows.push_back({L"list", k, L"На компьютере", L"", v.empty() ? L"" : v[0].pic});
        path = "me/playlists?limit=50";
        break;
    case Albums:
    case Artists: {
        bool artist = page.page == Artists;
        set<W> seen;
        for (auto &t : files) {
            W s = artist ? t.by : t.album;
            if (s.size() && seen.insert(lower(s)).second)
                rows.push_back({artist ? L"group-artist" : L"group-album", s,
                                artist ? L"Исполнитель на ПК" : t.by, L"", t.pic});
        }
        path = artist ? "me/following?type=artist&limit=50" : "me/albums?limit=50";
        break;
    }
    case Group:
        for (auto &t : files)
            if (lower(page.item.id == L"group-artist" ? t.by : t.album) == lower(page.item.name))
                rows.push_back(t);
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
        for (auto &t : files)
            if (lower(t.name + L" " + t.by + L" " + t.album).find(q) != W::npos)
                rows.push_back(t);
        if (!mode)
            for (auto &[k, v] : playlists)
                if (lower(k).find(q) != W::npos)
                    rows.push_back({L"list", k, L"На компьютере"});
        const S types[] = {"track,artist,album,playlist,show,episode",
                           "track",
                           "artist",
                           "album",
                           "playlist",
                           "show",
                           "episode"};
        if (mode > 1)
            rows.clear();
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
    return remote ? running : !paused;
}
void startLocal() {
    hasDelayedPlay = false;
    sdkWaiting = false;
    sdkPending = {};
    if (remote && (running || (useSDK && sdkRequested)))
        command("pause");
    remote = running = false;
    current = line.now.t;
    erase_if(recent, [](auto &t) { return t.id == current.id; });
    recent.insert(recent.begin(), current);
    if (recent.size() > 60)
        recent.pop_back();
    playFile(current);
    if (page.page == Queue || page.page == Recent)
        loadView();
    refresh();
}
void finished(bool ok) {
    if (ok && line.next(false)) {
        startLocal();
        return;
    }
    paused = true;
    positionMs = 0;
    ++generation;
    refresh();
}
void skip(int dir) {
    if (remote) {
        command(dir > 0 ? "next" : "previous", L"POST");
        return;
    }
    if (dir < 0 && positionMs > 3000) {
        playFile(current);
        return;
    }
    if (dir > 0 ? line.next(true) : line.back())
        startLocal();
    else if (!current.id.empty())
        playFile(current);
    else
        tell(L"Добавь треки в очередь");
}
void seekTo(int ms) {
    if (current.id.empty())
        return;
    ms = clamp(ms, 0, max(0, lengthMs.load() - 1));
    if (remote) {
        command("seek?position_ms=" + to_string(ms));
        positionMs = ms;
        lastTick = GetTickCount64();
    } else
        playFile(current, ms, paused);
}
void playRows(const List &v, int i) {
    if (i < 0 || i >= (int)v.size())
        return;
    Item t = v[i];
    if (t.id.starts_with(L"group-")) {
        go({Group, t});
        return;
    }
    if (t.id == L"list") {
        go({LocalList, t});
        return;
    }
    if (!t.song()) {
        go({Collection, t});
        return;
    }
    if (!t.cloud()) {
        if (&v == &rows && page.page == Queue && !remote) {
            line.jump(i);
            startLocal();
            return;
        }
        List local;
        int at = 0;
        for (int n = 0; n < (int)v.size(); n++)
            if (!v[n].cloud() && v[n].song()) {
                if (n == i)
                    at = (int)local.size();
                local.push_back(v[n]);
            }
        line.start(move(local), at);
        startLocal();
        return;
    }
    if (!online) {
        loginClick();
        return;
    }
    if (preferPC && !soloProcess) {
        go({Settings});
        tell(L"Подключи звук на этом ПК или выбери другое устройство");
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
    if (!remote) {
        ++generation;
        paused = true;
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
    if (useSDK && sdkWaiting) {
        sdkWaiting = false;
        sdkPending = {};
        running = false;
        tell(L"Запуск трека отменён");
        return;
    }
    if (current.id.empty()) {
        if (!rows.empty() && rows[0].song() && rows[0].id != L"list")
            playRows(rows, 0);
        else if (!line.mine.empty())
            skip(1);
        else if (!recent.empty())
            playRows(recent, 0);
        else if (!files.empty())
            playRows(files, 0);
        else if (online) {
            remote = true;
            command("play");
        } else
            pick(false);
        return;
    }
    if (remote) {
        if (useSDK)
            command((running || sdkRequested) ? "pause" : "play");
        else {
            running = !running;
            lastTick = GetTickCount64();
            command(running ? "play" : "pause");
        }
    } else if (paused && positionMs == 0)
        playFile(current);
    else
        paused = !paused;
    refresh();
}
int vol() {
    return remote ? rVolume : volume.load();
}
void setVol(int n, bool commit = true) {
    n = clamp(n, 0, 100);
    if (remote) {
        rVolume = n;
        if (commit)
            command("volume?volume_percent=" + to_string(n));
    } else
        volume = n;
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
    if (remote) {
        rShuffle = !rShuffle;
        command(rShuffle ? "shuffle?state=true" : "shuffle?state=false");
    } else {
        line.shuffled = !line.shuffled;
        line.deal();
        if (page.page == Queue)
            loadView();
    }
    refresh();
}
void repeatMode() {
    if (remote) {
        rRepeat = (rRepeat + 1) % 3;
        command(S("repeat?state=") + (rRepeat == 1 ? "context" : rRepeat == 2 ? "track" : "off"));
    } else
        line.repeat = (line.repeat + 1) % 3;
    refresh();
}
bool liked(const Item &t) {
    return t.cloud() ? likedCloud.count(t.id) != 0
                     : any_of(likes.begin(), likes.end(), [&](auto &a) { return a.id == t.id; });
}
void like(Item t) {
    if (t.cloud()) {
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
    } else {
        if (liked(t))
            erase_if(likes, [&](auto &a) { return a.id == t.id; });
        else
            likes.insert(likes.begin(), t);
        if (page.page == Liked)
            loadView();
        save();
        refresh();
    }
}
