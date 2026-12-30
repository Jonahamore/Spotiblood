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
void createList(Item t = {}) {
    if (!online) {
        loginClick();
        return;
    }
    prompt(L"Приватный плейлист Spotify", L"", [=](W s) {
        call("me/playlists", L"POST", {{"name", utf(s)}, {"public", false}}, [=](J j) {
            Item p = parseItem(j);
            syncLists();
            if (!t.id.empty())
                call("playlists/" + tail(p.id) + "/items", L"POST", {{"uris", J::array({utf(t.id)})}},
                     [p](J) { go({Collection, p}); });
            else
                go({Collection, p});
        });
    });
}
void addMenu() {
    createList();
}
void playlistMenu(Item t) {
    Menu m;
    m.add(L"Новый плейлист…", [t] { createList(t); });
    for (auto &p : remoteLists)
        m.add(p.name, [=] {
            call("playlists/" + tail(p.id) + "/items", L"POST", {{"uris", J::array({utf(t.id)})}}, [](J) {
                tell(L"Трек добавлен");
                if (page.page == Collection)
                    loadView();
            });
        });
    m.show();
}
void renameList(Item p) {
    prompt(L"Переименовать плейлист", p.name, [=](W s) {
        call("playlists/" + tail(p.id), L"PUT", {{"name", utf(s)}}, [=](J) {
            if (page.item.id == p.id)
                page.item.name = s;
            syncLists();
            loadView();
        });
    });
}
void itemMenu(Item t, int i = -1) {
    if (!t.cloud())
        return;
    Menu m;
    if (t.id.starts_with(L"spotify:playlist:"))
        m.add(L"Переименовать…", [=] { renameList(t); });
    if (t.song()) {
        m.add(L"В конец очереди", [=] { command("queue?uri=" + enc(t.id), L"POST"); });
        m.add(L"Добавить в плейлист…", [=] { playlistMenu(t); });
        if (page.page == Collection && page.item.id.starts_with(L"spotify:playlist:") && i >= 0)
            m.add(L"Убрать из плейлиста Spotify…", [=] {
                if (MessageBoxW(wnd, L"Убрать все вхождения этого трека из плейлиста?", t.name.c_str(),
                                MB_YESNO) == IDYES)
                    call("playlists/" + tail(page.item.id) + "/items", L"DELETE",
                         {{"items", J::array({J{{"uri", utf(t.id)}}})}}, [](J) { loadView(); });
            });
    }
    if (!t.id.starts_with(L"spotify:artist:"))
        m.add(L"Сохранить или убрать из медиатеки", [=] { like(t); });
    m.add(L"Открыть в Spotify", [=] { browse(t.url()); });
    m.add(L"Скопировать ссылку", [=] { copyText(t.url()); });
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
