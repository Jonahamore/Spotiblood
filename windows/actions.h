#pragma once
struct Menu {
    vector<pair<W, Task>> entries;
    void add(W label, Task fn) { entries.push_back({label, move(fn)}); }
    void show() {
        HMENU menu = CreatePopupMenu();
        int id = 0;
        for (auto &[name, fn] : entries)
            AppendMenuW(menu, MF_STRING, ++id, name.c_str());
        POINT p;
        GetCursorPos(&p);
        int choice = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, p.x, p.y, 0, wnd, nullptr);
        DestroyMenu(menu);
        if (choice)
            entries.at(choice - 1).second();
        refresh();
    }
};
HWND nameEdit;
function<void(W)> onName;
W promptTitle;
void prompt(W title, W value, function<void(W)> fn) {
    promptTitle = title;
    onName = fn;
    SetWindowTextW(nameEdit, value.c_str());
    ShowWindow(edit, SW_HIDE);
    ShowWindow(nameEdit, SW_SHOW);
    SetFocus(nameEdit);
    SendMessageW(nameEdit, EM_SETSEL, 0, -1);
    refresh();
}
void finishPrompt(bool ok) {
    wchar_t buf[160]{};
    GetWindowTextW(nameEdit, buf, 160);
    W s = buf;
    if (ok && s.find_first_not_of(L" \t") == W::npos) {
        tell(L"Введи название");
        return;
    }
    auto fn = onName;
    onName = {};
    ShowWindow(nameEdit, SW_HIDE);
    SetFocus(wnd);
    setupInput(page.page == Login ? clientId : query, false);
    if (ok && fn)
        fn(s);
    refresh();
}
void createList(bool cloud, Item t = {}) {
    prompt(cloud ? L"Приватный плейлист Spotify" : L"Плейлист на компьютере", L"", [=](W s) {
        if (cloud) {
            call("me/playlists", L"POST", {{"name", utf(s)}, {"public", false}}, [=](J j) {
                Item p = parseItem(j);
                syncLists();
                if (!t.id.empty())
                    call("playlists/" + tail(p.id) + "/items", L"POST", {{"uris", J::array({utf(t.id)})}},
                         [p](J) { go({Collection, p}); });
                else
                    go({Collection, p});
            });
            return;
        }
        if (playlists.contains(s)) {
            tell(L"Такой плейлист уже есть");
            return;
        }
        auto &v = playlists[s];
        uniqueAdd(v, t);
        save();
        go({LocalList, {L"list", s}});
    });
}
void addMenu() {
    Menu m;
    m.add(L"Добавить папку", [] { pick(); });
    m.add(L"Добавить файлы", [] { pick(false); });
    m.add(L"Создать локальный плейлист", [] { createList(false); });
    if (online)
        m.add(L"Создать плейлист Spotify", [] { createList(true); });
    m.show();
}
void playlistMenu(Item t) {
    Menu m;
    m.add(L"Новый плейлист…", [t] { createList(t.cloud(), t); });
    if (t.cloud()) {
        for (auto &p : remoteLists)
            m.add(p.name, [=] {
                call("playlists/" + tail(p.id) + "/items", L"POST", {{"uris", J::array({utf(t.id)})}}, [](J) {
                    tell(L"Трек добавлен");
                    if (page.page == Collection)
                        loadView();
                });
            });
    } else
        for (auto &[k, v] : playlists)
            m.add(k, [name = k, t] {
                uniqueAdd(playlists[name], t);
                save();
                tell(L"Сохранено · " + name);
                if (page.page == LocalList)
                    loadView();
            });
    m.show();
}
void renameList(Item p) {
    prompt(L"Переименовать плейлист", p.name, [=](W s) {
        if (p.cloud()) {
            call("playlists/" + tail(p.id), L"PUT", {{"name", utf(s)}}, [=](J) {
                if (page.item.id == p.id)
                    page.item.name = s;
                syncLists();
                loadView();
            });
            return;
        }
        if (playlists.contains(s)) {
            tell(L"Это имя уже занято");
            return;
        }
        if (playlists.contains(p.name)) {
            auto v = playlists.extract(p.name);
            v.key() = s;
            playlists.insert(move(v));
            if (page.page == LocalList)
                page.item.name = s;
            save();
            loadView();
        }
    });
}
void itemMenu(Item t, int i = -1) {
    if (t.id.starts_with(L"group-")) {
        go({Group, t});
        return;
    }
    Menu m;
    if (t.id == L"list" || t.id.starts_with(L"spotify:playlist:")) {
        m.add(L"Переименовать…", [=] { renameList(t); });
        if (!t.cloud())
            m.add(L"Удалить плейлист…", [=] {
                if (MessageBoxW(wnd, L"Удалить плейлист? Файлы останутся на диске.", t.name.c_str(),
                                MB_YESNO | MB_ICONQUESTION) == IDYES) {
                    playlists.erase(t.name);
                    save();
                    go({Playlists});
                }
            });
    }
    if (t.song() && t.id != L"list") {
        if (!t.cloud() && page.page == Queue && i >= 0) {
            for (int d : {-1, 1, 0})
                m.add(d == 0  ? L"Убрать из очереди"
                      : d < 0 ? L"Выше"
                              : L"Ниже",
                      [=] {
                          line.change(i, d);
                          loadView();
                      });
        } else {
            if (!t.cloud())
                m.add(L"Слушать следующим", [=] {
                    line.mine.push_front({t});
                    tell(L"Трек будет следующим");
                });
            m.add(L"В конец очереди", [=] {
                if (t.cloud())
                    command("queue?uri=" + enc(t.id), L"POST");
                else {
                    line.mine.push_back({t});
                    tell(L"Добавлено в очередь на компьютере");
                }
            });
        }
        m.add(L"Добавить в плейлист…", [=] { playlistMenu(t); });
        if (page.page == LocalList && i >= 0) {
            for (int d : {-1, 1})
                m.add(d < 0 ? L"Выше в плейлисте" : L"Ниже в плейлисте", [=] {
                    auto &v = playlists[page.item.name];
                    auto it = find_if(v.begin(), v.end(), [&](auto &a) { return a.id == t.id; });
                    if (it != v.end() && (it - v.begin() + d) >= 0 &&
                        (it - v.begin() + d) < (ptrdiff_t)v.size()) {
                        iter_swap(it, it + d);
                        save();
                        loadView();
                    }
                });
            m.add(L"Убрать из плейлиста", [=] {
                auto &v = playlists[page.item.name];
                erase_if(v, [=](auto &a) { return a.id == t.id; });
                save();
                loadView();
            });
        }
        if (page.page == Collection && page.item.id.starts_with(L"spotify:playlist:") && i >= 0)
            m.add(L"Убрать из плейлиста Spotify…", [=] {
                if (MessageBoxW(wnd, L"Убрать все вхождения этого трека из плейлиста?", t.name.c_str(),
                                MB_YESNO) == IDYES)
                    call("playlists/" + tail(page.item.id) + "/items", L"DELETE",
                         {{"items", J::array({J{{"uri", utf(t.id)}}})}}, [](J) { loadView(); });
            });
        if (page.page == Files)
            m.add(L"Убрать из списка на ПК", [=] {
                erase_if(files, [=](auto &a) { return a.id == t.id; });
                persistFiles();
                loadView();
            });
    }
    if (t.id != L"list" && !t.id.starts_with(L"spotify:artist:"))
        m.add(t.cloud()  ? L"Сохранить или убрать из медиатеки"
              : liked(t) ? L"Убрать из любимых"
                         : L"В любимые",
              [=] { like(t); });
    if (!t.cloud() && t.song()) {
        m.add(L"Перейти к альбому", [=] { go({Group, {L"group-album", t.album, t.by, L"", t.pic}}); });
        m.add(L"Все треки исполнителя",
              [=] { go({Group, {L"group-artist", t.by, L"Исполнитель на ПК", L"", t.pic}}); });
    }
    if (t.cloud()) {
        m.add(L"Открыть в Spotify", [=] { browse(t.url()); });
        m.add(L"Скопировать ссылку", [=] { copyText(t.url()); });
    }
    if (!m.entries.empty())
        m.show();
}
void sortView(int n) {
    static int sort = -1;
    static bool reverse = false;
    reverse = sort == n && !reverse;
    sort = n;
    stable_sort(rows.begin(), rows.end(), [=](auto &a, auto &b) {
        auto &l = reverse ? b : a;
        auto &r = reverse ? a : b;
        if (n == 2)
            return l.ms < r.ms;
        return _wcsicmp((n ? l.album : l.name).c_str(), (n ? r.album : r.name).c_str()) < 0;
    });
    refresh();
}
