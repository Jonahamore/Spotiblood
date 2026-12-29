#pragma once
Box searchBox, inputBox, seekBox, volumeBox, bar;
float eqY;
int dragging = 0, seekPreview = 0;
ULONGLONG lastMove = 0;
void locateEdit(HWND h, Box b) {
    int x = (int)round(b.x * dpi), y = (int)round(b.y * dpi), w = int(b.w * dpi), height = int(b.h * dpi);
    RECT rc{};
    GetWindowRect(h, &rc);
    MapWindowPoints(nullptr, wnd, (POINT *)&rc, 2);
    if (x != rc.left || y != rc.top || w != rc.right - rc.left || height != rc.bottom - rc.top)
        MoveWindow(h, x, y, w, height, TRUE);
}
void layout() {
    side = clamp(floor(Wd * .208f), 244.f, 315.f);
    L = side + 36;
    R = Wd - 36;
    C = R - L;
    bottom = Ht - 92;
    float sw = min(410.f, Wd - side - 391);
    searchBox = {side + 68, 10, sw, 44};
    inputBox = page.page == Login ? Box{L + 16, top + 287 - scroll, min(450.f, C) - 32, 23}
                                  : Box{searchBox.x + 44, 22, sw - 88, 23};
    if (page.page != Login || !onName)
        locateEdit(edit, inputBox);
    if (onName)
        locateEdit(nameEdit, {Wd / 2 - 171, Ht / 2 - 14, 340, 24});
}
void header() {
    show(art(6), {15, 11, 41, 41});
    text(L"Spotiblood", {60, 12, 120, 40}, 20, paper, 900);
    hit({14, 10, 155, 44}, [] { go({Home}); });
    tool(side - 55, 32, 0xe76b, [] { travel(false); }, L"Назад", history.empty() ? 0x646464 : paper, 16);
    tool(side - 20, 32, 0xe76c, [] { travel(true); }, L"Вперёд", future.empty() ? 0x646464 : paper, 16);
    float x = side + 35;
    Box home{x - 22, 10, 44, 44};
    box(home, home.hot() ? 0x3b3b3b : 0x252525, 22);
    icon(0xe80f, x, 32, 21, page.page == Home ? paper : sub);
    hit(home, [] { go({Home}); }, L"Главная");
    Box b = searchBox;
    box(b, grey, 22);
    if ((GetFocus() == edit && page.page != Login) || b.hot())
        ring(b, b.hot() ? 0x777777 : paper, 22, 1.5f);
    icon(0xe721, b.x + 23, 32, 19);
    if ((query.empty() && GetFocus() != edit) || page.page == Login)
        text(L"Что хочешь послушать?", {b.x + 44, 10, b.w - 80, 44}, 15, sub);
    hit(b, [] {
        if (page.page == Login)
            go({Search});
        else {
            ShowWindow(edit, SW_SHOW);
            SetFocus(edit);
        }
    });
    if (query.size() && page.page != Login)
        tool(
            b.x + b.w - 23, 32, 0xe711,
            [] {
                SetWindowTextW(edit, L"");
                SetFocus(edit);
            },
            L"Очистить", paper, 14);
    else if (b.w > 286) {
        ring({b.x + b.w - 33, 21, 20, 22}, 0x777777, 4);
        text(L"/", {b.x + b.w - 33, 20, 20, 22}, 13, sub, 500, 1);
    }
    button(
        {Wd - 304, 15, 113, 35}, online ? profile : L"Войти",
        [] {
            if (online)
                go({Settings});
            else
                loginClick();
        },
        online ? grey : paper, online ? paper : black);
    tool(Wd - 162, 32, 0xe713, [] { go({Settings}); }, L"Настройки", sub, 19);
    for (int n = 0; n < 3; n++) {
        Box zone{Wd - 138 + n * 46, 0, 46, 60};
        if (zone.hot())
            box(zone, n == 2 ? 0xc42b1c : grey);
        icon(n == 0 ? 0xe921 : n == 1 ? IsZoomed(wnd) ? 0xe923 : 0xe922 : 0xe8bb, zone.x + 23, 30, 12, paper);
        hit(
            zone,
            [n] {
                if (n == 2)
                    PostMessageW(wnd, WM_CLOSE, 0, 0);
                else
                    ShowWindow(wnd, n == 0 ? SW_MINIMIZE : IsZoomed(wnd) ? SW_RESTORE : SW_MAXIMIZE);
            },
            n == 2 ? (closeToTray ? L"Свернуть в трей" : L"Выйти из Spotiblood") : L"");
    }
}
void sidebar() {
    box({8, top, side - 8, bottom - top}, panel, 9);
    icon(0xe8f1, 36, top + 31, 21, paper);
    text(L"Медиатека", {56, top + 10, side - 100, 40}, 17, paper, 700);
    tool(side - 29, top + 31, 0xe710, addMenu, L"Добавить музыку или плейлист", sub, 17);
    bounds = {8, top + 58, side - 8, bottom - top - 114};
    clip(bounds);
    float y = bounds.y - sideScroll;
    auto row = [&](Page p, int a, wchar_t glyph, Item t = Item{}) {
        W name = t.name.empty() ? labels[p] : t.name;
        Box z{16, y, side - 24, a >= 0 || t.id.size() ? 56.f : 41.f};
        if (y + z.h >= bounds.y && y < bottom - 54) {
            bool active = page.page == p && page.item.name == t.name;
            if (z.hot() || active)
                box(z, z.hot() ? 0x342427 : 0x32191f, 6);
            if (a >= 0 || t.id.size()) {
                Box img{25, y + 8, 40, 40};
                if (a >= 0)
                    show(art(1 + a), img, 4);
                else
                    coverArt(t, img);
                text(name, {77, y + 5, side - 96, 24}, 14, active ? accent : paper, 600);
                W subtitle = p == Liked       ? L"Избранное"
                             : p == Files     ? L"Локальные файлы"
                             : p == Recent    ? L"История"
                             : p == LocalList ? L"Плейлист на ПК"
                                              : L"Spotify";
                text(subtitle, {77, y + 28, side - 96, 20}, 12.5f, sub);
            } else {
                icon(glyph, 43, y + 20, 18, active ? accent : sub);
                text(name, {69, y, side - 86, 40}, 14.5f, active ? accent : sub, 600);
            }
            hit(
                z, [p, t] { go({p, t}); }, L"",
                [t] {
                    if (t.id.size())
                        itemMenu(t);
                });
        }
        y += z.h + 2;
    };
    row(Liked, 0, 0);
    row(Files, 1, 0);
    row(Recent, 2, 0);
    box({26, y + 11, side - 44, 1}, 0x292929);
    y += 23;
    row(Albums, -1, 0xe93c);
    row(Artists, -1, 0xe77b);
    row(Shows, -1, 0xe720);
    box({26, y + 11, side - 44, 1}, 0x292929);
    y += 23;
    row(Playlists, -1, 0xe8fd);
    for (auto &[name, v] : playlists)
        row(LocalList, -1, 0, {L"list", name, L"", L"", v.empty() ? L"" : v[0].pic});
    for (auto &t : remoteLists)
        row(Collection, -1, 0, t);
    if (playlists.empty() && remoteLists.empty()) {
        Box z{27, y + 8, side - 48, 34};
        text(L"+   Создать плейлист", z, 14, z.hot() ? paper : sub, 600);
        hit(z, [] { createList(online); });
        y += 50;
    }
    sideEnd = max(0.f, y + sideScroll - bounds.y - bounds.h + 8);
    pop();
    bounds = {0, 0, Wd, Ht};
    box({26, bottom - 54, side - 44, 1}, 0x292929);
    Box d{18, bottom - 49, side - 26, 44};
    if (d.hot())
        box(d, grey, 6);
    icon(0xe772, 42, bottom - 27, 18, remote ? accent : sub);
    text(useSDK     ? L"Этот компьютер"
         : preferPC ? (soloState == SoloState::Ready ? L"Spotiblood · этот ПК" : L"Подключить звук")
         : remote && device.size() ? device
                                   : L"Устройства",
         {65, bottom - 49, side - 105, 44}, 13, remote ? accent : sub, 600);
    icon(0xe70d, side - 27, bottom - 27, 12);
    hit(d, [] { go({Devices}); }, L"Устройства");
}
void footer() {
    float y = bottom + 34, m = Wd / 2;
    Box area{16, bottom + 13, Wd * .24f, 66};
    coverArt(current, {18, bottom + 17, 58, 58}, 6);
    if (current.id.empty()) {
        text(L"Ничего не играет", {89, y - 10, area.w - 70, 23}, 14, paper, 600);
        text(L"Выбрать файл", {89, y + 13, area.w - 70, 22}, 13, area.hot() ? paper : sub);
        hit(area, [] { pick(false); });
    } else {
        text(current.name, {89, y - 10, area.w - 103, 23}, 14, paper, 600);
        text(current.by, {89, y + 13, area.w - 103, 22}, 13, sub);
        hit(area, [] { go({Now}); }, L"Сейчас играет", [] { itemMenu(current); });
        tool(
            area.x + area.w - 8, y + 12, liked(current) ? 0xeb52 : 0xeb51, [] { like(current); }, L"В любимые",
            liked(current) ? accent : sub);
    }
    bool sh = remote ? rShuffle : line.shuffled;
    int rep = remote ? rRepeat : line.repeat;
    tool(m - 94, y, 0xe8b1, shuffleMode, L"Перемешать · S", sh ? accent : sub, 17);
    tool(m - 49, y, 0xe892, [] { skip(-1); }, L"Предыдущий", paper, 18);
    Box p{m - 19, y - 19, 38, 38};
    circle(m, y, p.hot() ? 20.f : 18.5f, 0xe81938);
    playIcon(m, y, 17, paper, playing());
    hit(p, toggle, L"Пауза / воспроизведение · Пробел");
    tool(m + 49, y, 0xe893, [] { skip(1); }, L"Следующий", paper, 18);
    tool(m + 94, y, rep == 2 ? 0xe8ed : 0xe8ee, repeatMode, L"Повтор · R", rep ? accent : sub, 17);
    if (sh)
        circle(m - 94, y + 15, 2, accent);
    if (rep)
        circle(m + 94, y + 15, 2, accent);
    float bw = min(465.f, Wd * .337f);
    seekBox = {m - bw / 2, y + 22, bw, 18};
    int ms = dragging == 1 ? seekPreview : positionMs.load();
    text(tmstr(ms), {seekBox.x - 56, y + 18, 46, 25}, 12, sub, 400, 2);
    text(tmstr(lengthMs), {m + bw / 2 + 10, y + 18, 52, 25}, 12, sub);
    auto slider = [](Box b, float v, int id) {
        bool hot = b.hot() || dragging == id;
        box({b.x, b.y + 7, b.w, 4}, 0x505050, 2);
        box({b.x, b.y + 7, b.w * v, 4}, hot ? 0xff6275 : accent, 2);
        if (hot)
            circle(b.x + b.w * v, b.y + 9, 6, paper);
        hit(b, [] {}, L"", {}, id);
    };
    slider(seekBox, clamp(ms / (float)max(1, lengthMs.load()), 0.f, 1.f), 1);
    float w = Wd < 1060 ? 65.f : 95.f, X = Wd - 24 - w;
    volumeBox = {X, bottom + 38, w, 18};
    slider(volumeBox, vol() / 100.f, 2);
    tool(X - 22, bottom + 47, vol() ? 0xe995 : 0xe74f, mute, L"Громкость · M", sub, 17);
    tool(
        X - 59, bottom + 47, 0xe772, [] { go({Devices}); }, L"Устройства", page.page == Devices ? accent : sub,
        17);
    tool(
        X - 94, bottom + 47, 0xe90b, [] { go({Queue}); }, L"Очередь · Q", page.page == Queue ? accent : sub,
        18);
    tool(
        X - 129, bottom + 47, 0xe9e9, [] { go({Equalizer}); }, L"Эквалайзер · E",
        page.page == Equalizer ? accent : sub, 17);
}
float home(float y) {
    bool empty = !online && files.empty();
    float h = clamp(C * .30f, 196.f, 324.f);
    Box hero{L, y, C, h};
    clip(hero);
    show(art(0), {L, y, C, h}, 10);
    pop();
    float x = L + clamp(C * .038f, 24.f, 48.f), s = y + h / 2;
    bool compactUI = C < 760;
    SYSTEMTIME time;
    GetLocalTime(&time);
    W greeting = time.wHour < 5    ? L"Доброй ночи"
                 : time.wHour < 12 ? L"Доброе утро"
                 : time.wHour < 18 ? L"Добрый день"
                                   : L"Добрый вечер";
    text(empty ? L"S P O T I B L O O D    /    W I N D O W S" : L"М О Я   М Е Д И А Т Е К А",
         {x, s - 87, C * .53f, 23}, 11, 0xffa8ac, 700);
    text(empty ? L"Твоя музыка" : greeting, {x - 2, s - 64, C * .56f, 63}, clamp(C * .056f, 33.f, 63.f), paper,
         900);
    text(empty ? (compactUI ? L"Spotify и музыка с компьютера" : L"Spotify и треки с компьютера в одном месте.")
         : online ? profile
                  : L"Треков на компьютере · " + to_wstring(files.size()),
         {x, s + 2, C * .54f, 29}, compactUI ? 14.f : 16.f, 0xffe8e8, 500);
    float bw = compactUI ? 154.f : 182.f;
    if (!online)
        button(
            {x, s + 48, bw, 42}, compactUI ? L"Войти в Spotify" : L"Подключить Spotify", [] { loginClick(); },
            accent, black);
    else if (useSDK && !streamPermission)
        button({x, s + 48, bw, 42}, L"Войти для звука", loginClick, accent, black);
    else
        button({x, s + 48, bw, 42}, L"Любимые треки", [] { go({Liked}); }, accent, black);
    button(
        {x + bw + 12, s + 48, compactUI ? 124.f : 158.f, 42}, compactUI ? L"Из папки" : L"Добавить папку",
        [] { pick(); }, 0);
    y += h + 26;
    auto shelf = [&](W name, const List *data) {
        text(name, {L, y, C, 35}, 24, paper, 800);
        y += 51;
        int n = data ? min(5, (int)data->size()) : 5;
        float gap = clamp(C * .023f, 14.f, 25.f), sz = floor((C - gap * 4) / 5);
        for (int i = 0; i < n; i++) {
            float left = L + i * (sz + gap);
            Box b{left - 8, y - 8, sz + 16, sz + 65};
            if (b.hot())
                box(b, grey, 7);
            Item t;
            if (data)
                t = data->at(i);
            else {
                t.name = labels[i + 1];
                const W caption[] = {L"Избранное", L"Локальные файлы", L"История", L"На очереди",
                                     L"Настройки звука"};
                t.by = caption[i];
            }
            if (data)
                coverArt(t, {left, y, sz, sz}, 6);
            else
                show(art(i + 1), {left, y, sz, sz}, 6);
            text(t.name, {left, y + sz + 8, sz + 5, 24}, C < 780 ? 13.5f : 15.5f, paper, 700);
            text(t.by, {left, y + sz + 32, sz, 21}, 13, sub);
            hit(
                b,
                [i, data] {
                    if (data)
                        playRows(*data, i);
                    else
                        go({(Page)(i + 1)});
                },
                L"",
                [data, t] {
                    if (data)
                        itemMenu(t);
                });
        }
        y += sz + 65;
    };
    if (!remoteRecent.empty())
        shelf(L"Недавно в Spotify", &remoteRecent);
    if (!recent.empty())
        shelf(L"Недавно на компьютере", &recent);
    else if (!files.empty())
        shelf(L"На компьютере", &files);
    shelf(L"Быстрый доступ", nullptr);
    if (!remoteLists.empty())
        shelf(L"Твои плейлисты", &remoteLists);
    return y;
}

float heading(float y, W title, W desc = L"") {
    text(title, {L, y, C, 52}, 34, paper, 900);
    if (desc.empty())
        return y + 70;
    text(desc, {L, y + 55, C, 26}, 15, sub);
    return y + 104;
}
float settings(float y) {
    if (page.page == Login) {
        if (simpleLogin()) {
            y = heading(y, L"Вход в Spotify", L"Музыка будет играть прямо здесь. Понадобится Spotify Premium.");
            float size = min(C * .32f, 232.f);
            show(art(2), {L, y, size, size}, 8);
            float x = L + size + 25;
            float space = R - x;
            text(waiting ? L"Заверши вход в браузере" : L"Всё готово для входа", {x, y, space, 44},
                 C > 730 ? 23.f : 19.f, paper, 800);
            text(L"Подтверди доступ к воспроизведению.", {x, y + 50, space, 25}, 14, sub);
            text(L"Телефон и ключ Soloist не нужны.", {x, y + 76, space, 25}, 14, sub);
            button({x, y + 124, 212, 43}, waiting ? L"Отменить вход" : L"Войти через Spotify", signIn, accent,
                   black);
            Box more{L, y + size + 27, 210, 34};
            text(L"Настройки подключения", more, 14, more.hot() ? paper : sub, 600);
            hit(more, [] {
                if (!waiting) {
                    configureId = true;
                    setupInput(clientId, true);
                }
            });
            return y + size + 88;
        }
        y = heading(y, L"Подключить Spotify",
                    L"Для личного доступа нужен Spotify Premium. Вход пройдёт в браузере.");
        button(
            {L, y, 206, 38}, L"1. Открыть Dashboard",
            [] { browse(L"https://developer.spotify.com/dashboard"); }, paper, black);
        text(L"Создай приложение и добавь Redirect URI", {L + 220, y, C - 220, 38}, 14, sub);
        box({L, y + 53, min(C, 450.f), 44}, grey, 7);
        text(wide(redirect), {L + 15, y + 53, 350, 44}, 15, paper, 600);
        tool(
            L + min(C, 450.f) - 26, y + 75, 0xe8c8,
            [] {
                copyText(wide(redirect));
                tell(L"Адрес скопирован");
            },
            L"Скопировать");
        text(L"2. Вставь Client ID из настроек приложения", {L, y + 117, C, 29}, 16, paper, 700);
        Box fieldBox{L, top + 275, min(450.f, C), 46};
        box(fieldBox, grey, 7);
        ring(fieldBox, GetFocus() == edit ? accent : 0x686868, 7);
        hit(fieldBox, [] { SetFocus(edit); });
        text(L"Client Secret и пароль здесь не нужны.", {L, top + 329, C, 24}, 13, sub);
        button({L, top + 370, 203, 43}, waiting ? L"Отменить вход" : L"Войти через Spotify", signIn, accent,
               black);
        button({L + 217, top + 370, 192, 43}, L"Настройки звука", [] { go({Settings}); });
        text(L"После входа звук будет воспроизводиться на этом ПК через браузер.", {L, top + 430, C, 28}, 14,
             sub);
        return top + 468;
    }
    if (page.page == Devices) {
        y = heading(y, L"Устройства",
                    L"Выбери, где слушать Spotify. Локальные файлы всегда играют на этом ПК.");
        button(
            {L, y, 176, 38}, online ? L"Обновить" : L"Войти в Spotify",
            [] {
                if (online)
                    loadView();
                else
                    loginClick();
            },
            accent, black);
        button({L + 188, y, 185, 38}, L"Настройки звука", [] { go({Settings}); });
        y += 62;
        if (devices.empty())
            text(loading           ? L"Поиск устройств…"
                 : problem.empty() ? L"Нажми на трек, чтобы начать воспроизведение на этом ПК."
                                   : problem,
                 {L, y, C, 40}, 16, sub);
        for (auto &t : devices) {
            Box b{L, y, C, 65};
            box(b, b.hot() ? 0x313131 : grey, 6);
            icon(0xe772, L + 30, y + 32, 22);
            text(t.name, {L + 60, y + 6, C - 175, 29}, 16, paper, 700);
            text(t.by, {L + 60, y + 32, C - 175, 22}, 13, sub);
            text(t.album, {R - 127, y, 110, 65}, 14, accent, 700, 2);
            hit(b, [t] {
                if (useSDK && !sdkDevice.empty() && t.id == sdkDevice) {
                    tell(L"Звук уже настроен на этот ПК");
                    return;
                }
                if (t.name == L"Spotiblood" && soloProcess && soloState == SoloState::Ready) {
                    selectOutput(true);
                    chosen = t.id;
                    device = t.name;
                    save();
                    tell(L"Звук на этом ПК");
                    return;
                }
                call("me/player", L"PUT", {{"device_ids", J::array({utf(t.id)})}, {"play", false}}, [t](J) {
                    selectOutput(false);
                    save();
                    chosen = t.id;
                    device = t.name;
                    paused = true;
                    ++generation;
                    remote = true;
                    current = {};
                    running = false;
                    positionMs = lengthMs = 0;
                    nextPoll = GetTickCount64() + 800;
                    loadView();
                    tell(L"Выбрано · " + t.name);
                });
            });
            y += 73;
        }
        return y + 60;
    }
    y = heading(y, L"Настройки", online ? L"Spotify   /   " + profile : L"Spotify не подключён");
    button(
        {L, y, 187, 38}, online ? L"Выйти из Spotify" : L"Подключить Spotify",
        [] {
            if (online)
                logout();
            else
                loginClick();
        },
        online ? grey : accent, online ? paper : black);
    button({L + 201, y, 167, 38}, L"Устройства", [] { go({Devices}); });
    y += 60;
    Box trayRow{L, y, C, 64};
    text(L"Продолжать воспроизведение после закрытия окна", {L, y, C - 76, 27}, C < 675 ? 15.f : 17.f, paper,
         700);
    text(closeToTray ? L"Крестик сворачивает плеер в трей. Для выхода нажми правой кнопкой на значок."
                     : L"Крестик закрывает Spotiblood и останавливает музыку.",
         {L, y + 28, C - 72, 26}, C < 700 ? 12.f : 13.f, sub);
    float sx = R - 52;
    box({sx, y + 12, 50, 28},
        closeToTray ? (trayRow.hot() ? 0xff3554 : accent) : (trayRow.hot() ? 0x747474 : 0x505050), 14);
    circle(sx + (closeToTray ? 36.f : 14.f), y + 26, 10, paper);
    hit(
        trayRow,
        [] {
            closeToTray = !closeToTray;
            try {
                save();
            } catch (...) {
                closeToTray = !closeToTray;
                throw;
            }
            refresh();
        },
        L"Работа в фоне");
    y += 76;
    text(L"Звук на этом ПК", {L, y, C, 35}, 24, paper, 800);
    y += 45;
    text(L"Spotify Web Playback   ·   Без ключа Soloist и привязки телефона", {L, y, C, 28}, 15, paper, 600);
    y += 37;
    text(!online             ? L"Войди в Spotify. Для воспроизведения нужен Premium."
         : !useSDK           ? L"Сейчас выбран другой способ воспроизведения."
         : !streamPermission ? L"Разреши Spotiblood проигрывать музыку через твой аккаунт."
                             : sdkStatus,
         {L, y, C, 28}, 14, sub);
    y += 46;
    button(
        {L, y, 214, 39},
        !online || !streamPermission ? L"Войти через Spotify"
        : !useSDK                    ? L"Слушать на этом ПК"
        : engine                     ? L"Остановить модуль"
                                     : L"Подключить звук",
        [] {
            if (!useSDK)
                useBrowser();
            if (!online || !streamPermission)
                loginClick();
            else if (engine) {
                shutdownSDK();
                if (remote)
                    running = false;
                refresh();
            } else
                startSDK();
        },
        accent, black);
    button({L + 226, y, 228, 39}, advancedAudio ? L"Скрыть настройки Soloist" : L"Дополнительно · Soloist", [] {
        advancedAudio = !advancedAudio;
        refresh();
    });
    y += 59;
    if (online && streamPermission && useSDK && (!engine || (sdkGesture && !engine->windowed))) {
        button(
            {L, y, 178, 34}, L"Запуск с окном",
            [] {
                bool retry = engine && sdkGesture && remote && current.cloud();
                auto track = current.id;
                shutdownSDK();
                if (retry) {
                    sdkPending = {{"uris", J::array({utf(track)})}, {"position_ms", max(0, positionMs.load())}};
                    sdkWaiting = true;
                }
                startSDK(true);
            },
            grey, paper, 13);
        text(L"Если браузер запросит разрешение на звук.", {L + 191, y, C - 191, 34}, 13, sub);
    } else
        text(engine && engine->windowed ? L"Запуск с окном включён до остановки модуля."
                                        : L"Chrome или Edge работает в фоне без окна.",
             {L, y, C, 25}, 14, sub);
    y += 55;
    if (advancedAudio) {
        text(L"Spotify Soloist", {L, y, C, 35}, 24, paper, 800);
        y += 42;
        text(L"Spotify Soloist воспроизводит треки без открытого Spotify. Нужен Premium.", {L, y, C, 25}, 14,
             sub);
        y += 37;
        bool ready = soloState == SoloState::Ready;
        Box info{L, y, C, 64};
        box(info, 0x261a1d, 8);
        icon(0xe772, L + 27, y + 32, 21, accent);
        text(soloStatus, {L + 53, y, C - 65, 64}, C < 720 ? 13.f : 14.f, paper, 600);
        y += 81;
        if (soloPath.empty()) {
            button(
                {L, y, 204, 39}, L"Скачать Soloist",
                [] {
                    browse(L"https://developer.spotify.com/personal/documentation/soloist/reference/"
                           L"downloads-and-updates");
                },
                accent, black);
            button({L + 217, y, 204, 39}, L"Выбрать soloist.exe", [] { pick(false, true); });
            y += 57;
            text(L"Распакуй архив Windows x86_64 и укажи путь к soloist.exe.", {L, y, C, 27}, 14, sub);
            y += 45;
        } else {
            if (!ready) {
                button(
                    {L, y, 178, 39}, L"1. Получить ключ",
                    [] { browse(L"https://developer.spotify.com/dashboard/soloist"); }, accent, black);
                button({L + 190, y, 168, 39}, L"2. Ввести ключ", [] { runOnPC(true); });
                button({L + 370, y, 202, 39}, soloProcess ? L"Остановить" : L"Ключ уже сохранён", [] {
                    if (soloProcess) {
                        stopSolo();
                        selectOutput(true);
                        autoSolo = false;
                        save();
                    } else
                        runOnPC(false);
                });
                y += 54;
                text(L"При первой настройке открой Spotify на телефоне в той же сети.", {L, y, C, 23}, 14, sub);
                y += 25;
                text(L"В устройствах выбери Spotiblood. Дальше плеер запустится сам.", {L, y, C, 23}, 14, sub);
                y += 39;
            } else {
                button(
                    {L, y, 197, 39}, preferPC ? L"К музыке" : L"Слушать на ПК",
                    [] {
                        if (!preferPC) {
                            selectOutput(true);
                            save();
                        }
                        go({Home});
                    },
                    accent, black);
                button({L + 211, y, 183, 39}, L"Остановить плеер", [] {
                    stopSolo();
                    selectOutput(true);
                    autoSolo = false;
                    save();
                });
                y += 54;
            }
            button(
                {L, y, 192, 34}, preferPC ? L"Другие устройства" : L"Выбрать этот ПК",
                [] {
                    if (preferPC) {
                        selectOutput(false);
                        save();
                        go({Devices});
                    } else if (soloState == SoloState::Ready) {
                        selectOutput(true);
                        save();
                    } else
                        runOnPC(false);
                },
                grey, paper, 13);
            button({L + 204, y, 180, 34}, L"Сменить файл", [] { pick(false, true); }, grey, paper, 13);
            button(
                {L + 396, y, 177, 34}, L"Обновить Soloist",
                [] {
                    browse(L"https://developer.spotify.com/personal/documentation/soloist/reference/"
                           L"downloads-and-updates");
                },
                grey, paper, 13);
            y += 58;
        }
    }
    text(L"Управление", {L, y, C, 34}, 23, paper, 700);
    y += 45;
    for (auto s :
         {L"Пробел     Пуск и пауза             Ctrl + ← / →     Смена трека             ← / →     5 секунд",
          L"Ctrl + O     Открыть файлы       Ctrl + L     Поиск       Ctrl + N     Новый плейлист",
          L"Q     Очередь       E     Эквалайзер       P     Сейчас играет       S     Перемешать       R     "
          L"Повтор",
          L"Правый клик по треку открывает меню. Файлы и папки можно перетащить в окно."}) {
        text(s, {L, y, C, 28}, 14, sub);
        y += 31;
    }
    y += 25;
    text(L"Spotiblood для Windows   ·   0.4.0   ·   Неофициальный клиент", {L, y, C, 31}, 14, sub);
    button({L, y + 44, 178, 36}, L"Лицензии", [] {
        Menu m;
        for (int id = 40; id <= 42; id++) {
            W name = id == 40 ? L"Bloodify · MIT" : id == 41 ? L"JSON for Modern C++ · MIT" : L"curl";
            m.add(name, [id, name] {
                auto res = FindResourceW(nullptr, MAKEINTRESOURCEW(id), RT_RCDATA);
                auto text =
                    wide(S((char *)LockResource(LoadResource(nullptr, res)), SizeofResource(nullptr, res)));
                MessageBoxW(wnd, text.c_str(), name.c_str(), MB_OK);
            });
        }
        m.show();
    });
    return y + 104;
}
float equalizer(float y) {
    y = heading(y, L"Эквалайзер", L"Для файлов с компьютера  ·  Диапазон от −12 до +12 дБ");
    float step = C / 6;
    for (int i = 0; i < 12; i++)
        button(
            {L + (i % 6) * step, y + (i / 6) * 44, step - 7, 34}, presets[i],
            [i] {
                setPreset(i);
                refresh();
            },
            preset == i ? paper : grey, preset == i ? black : paper, C < 740 ? 12.f : 13.5f);
    y += 150;
    eqY = y;
    step = C / 11;
    const W hz[] = {L"Pre", L"31", L"62", L"125", L"250", L"500", L"1k", L"2k", L"4k", L"8k", L"16k"};
    for (int i = 0; i < 11; i++) {
        float x = L + (i + .5f) * step, v = gains[i], ty = y + (12 - v) * 8;
        text(hz[i], {x - 25, y + 205, 50, 25}, 14, sub, 600, 1);
        wchar_t d[26];
        swprintf_s(d, L"%+.1f", v);
        text(d, {x - 29, y - 43, 58, 25}, 14, paper, 600, 1);
        box({x - 2, y, 4, 192}, 0x454545, 2);
        box({x - 2, min(y + 96, ty), 4, abs(ty - y - 96)}, accent, 2);
        circle(x, ty, 8, paper);
        hit({x - 17, y - 9, 34, 210}, [] {}, L"", {}, 10 + i);
    }
    return y + 238;
}
float table(float y) {
    bool detail = page.page == Collection || page.page == LocalList || page.page == Group;
    W name = detail ? page.item.name : labels[page.page];
    if (page.page == Search) {
        name = page.query.empty() ? L"Поиск" : L"Поиск  /  " + page.query;
    }
    if (detail) {
        coverArt(page.item, {L, y, 104, 104});
        text(page.item.by.empty() ? L"Локальный плейлист" : page.item.by, {L + 124, y + 11, C - 124, 24}, 14,
             sub);
        text(name, {L + 123, y + 35, C - 176, 56}, 32, paper, 900);
        if (page.page != Group)
            tool(R - 25, y + 59, 0xe712, [] { itemMenu(page.item); }, L"Действия");
        y += 125;
    } else
        y = heading(y, name);
    if (page.page == Search) {
        const W kinds[] = {L"Все", L"Треки", L"Артисты", L"Альбомы", L"Плейлисты", L"Подкасты", L"Выпуски"};
        float bw = min(105.f, C / 7);
        for (int i = 0; i < 7; i++)
            button(
                {L + i * bw, y, bw - 5, 33}, kinds[i],
                [i] {
                    mode = i;
                    loadView();
                },
                mode == i ? paper : grey, mode == i ? black : paper, 12.5f);
        y += 53;
    }
    bool canPlay = !rows.empty() && rows[0].song() && rows[0].id != L"list";
    float x = L;
    if (canPlay) {
        Box b{x, y, 44, 44};
        circle(x + 22, y + 22, b.hot() ? 23.f : 22.f, accent);
        playIcon(x + 22, y + 22, 19, black);
        hit(b, [] { playRows(rows, 0); }, L"Слушать");
        x += 60;
    }
    if (page.page == Files || page.page == LocalList) {
        button({x, y + 3, 163, 39}, L"Добавить файлы", [] { pick(false); });
        x += 177;
        if (page.page == Files)
            button({x, y + 3, 176, 39}, L"Добавить папку", [] { pick(); });
    } else if (page.page == Playlists) {
        button({x, y + 3, 202, 39}, L"Создать плейлист", addMenu, accent, black);
    } else if (!online && (cloudPage() || page.page == Liked || page.page == Recent || page.page == Search))
        button({x, y + 3, 210, 39}, L"Подключить Spotify", [] { loginClick(); }, accent, black);
    else if (page.page == Queue && !remote && !rows.empty())
        button({x, y + 3, 188, 39}, L"Очистить очередь", [] {
            line.mine.clear();
            line.rest.clear();
            loadView();
        });
    else
        text(loading ? L"Загрузка…" : L"В списке · " + to_wstring(rows.size()), {x, y, C - 150, 44}, 14, sub);
    tool(R - 21, y + 22, 0xe72c, [] { loadView(); }, L"Обновить", sub, 17);
    y += 65;
    if (rows.empty()) {
        W msg = loading               ? L"Загрузка…"
                : !problem.empty()    ? problem
                : page.page == Files  ? L"Перетащи файлы или папку с музыкой прямо в окно."
                : page.page == Liked  ? L"Нажми на сердце рядом с треком, чтобы сохранить его."
                : page.page == Search ? (page.query.empty() ? L"Введи название трека, альбома или исполнителя."
                                                            : L"Совпадений нет.")
                : page.page == Queue  ? L"Добавь треки через меню правой кнопки мыши."
                : page.page == LocalList
                    ? L"В разделе «На компьютере» нажми правой кнопкой на трек и выбери плейлист."
                : cloudPage() && !online ? L"Войди, чтобы увидеть свою медиатеку Spotify."
                                         : L"Здесь пока пусто";
        text(msg, {L, y + 60, C, 48}, 15, sub, 500, 1);
        return y + 156;
    }
    float album = L + C * .52f;
    text(L"#", {L, y, 41, 33}, 14, sub, 400, 1);
    text(L"Название", {L + 48, y, 235, 33}, 13, sub, 600);
    text(L"Альбом", {album, y, 120, 33}, 13, sub, 600);
    icon(0xe823, R - 76, y + 17, 15);
    if (page.page != Queue) {
        hit({L + 44, y, 227, 33}, [] { sortView(0); }, L"Сортировать");
        hit({album, y, 114, 33}, [] { sortView(1); }, L"Сортировать");
        hit({R - 100, y, 48, 33}, [] { sortView(2); }, L"По длительности");
    }
    box({L, y + 36, C, 1}, 0x343434);
    y += 44;
    int first = max(0, (int)((top - y) / 58));
    for (int i = first; i < (int)rows.size() && y + 58 * i < bottom; i++) {
        auto &t = rows[i];
        float yy = y + 58 * i;
        Box b{L, yy, C, 56};
        if (b.hot())
            box(b, 0x282828, 5);
        bool active = t.id == current.id;
        if (b.hot())
            playIcon(L + 21, yy + 28, 15, paper);
        else
            text(to_wstring(i + 1), {L, yy, 41, 56}, 14, active ? accent : sub, 400, 1);
        coverArt(t, {L + 46, yy + 7, 42, 42}, 4);
        text(t.name, {L + 101, yy + 5, album - L - 116, 24}, 15, active ? accent : paper, 600);
        text(t.by, {L + 101, yy + 28, album - L - 116, 21}, 13, sub);
        text(t.album, {album, yy, R - album - 150, 56}, 13, sub);
        if (t.ms > 0)
            text(tmstr(t.ms), {R - 115, yy, 57, 56}, 13, sub, 400, 2);
        hit(b, [i] { playRows(rows, i); }, L"", [t, i] { itemMenu(t, i); });
        if (t.song() && (b.hot() || liked(t)))
            tool(
                R - 130, yy + 28, liked(t) ? 0xeb52 : 0xeb51, [t] { like(t); }, L"В любимые",
                liked(t) ? accent : sub, 16);
        if (!t.id.starts_with(L"group-"))
            tool(R - 25, yy + 28, 0xe712, [t, i] { itemMenu(t, i); }, L"Действия");
    }
    y += rows.size() * 58;
    if (!more.empty() && !loading) {
        button({L, y + 14, 173, 37}, L"Показать ещё", [] { fetchRows(more); });
        y += 60;
    }
    if (loading || problem.size()) {
        text(loading ? L"Загрузка…" : problem, {L, y, C, 43}, 14, sub);
        y += 47;
    }
    return y + 26;
}
#include "lyrics.h"
float nowView(float y) {
    y = heading(y, L"Сейчас играет", remote ? device : L"Этот компьютер");
    float s = min(C * .42f, 320.f), x = L + s + 33;
    coverArt(current, {L, y, s, s}, 8);
    text(current.name.empty() ? L"Ничего не играет" : current.name, {x, y + 25, R - x, 52}, 29, paper, 800);
    text(current.by, {x, y + 80, R - x, 35}, 20, sub, 600);
    text(current.album, {x, y + 117, R - x, 32}, 15, sub);
    if (!current.id.empty())
        button({x, y + 175, 181, 41}, remote ? L"Открыть Spotify" : L"Меню трека", [] {
            if (remote)
                browse(current.url());
            else
                itemMenu(current);
        });
    if (!remote && !current.id.empty())
        button({x, y + 228, 181, 38}, L"Сменить вид  ·  V", [] {
            visual = (visual + 1) % 3;
            refresh();
        });
    y += s + 24;
    if (!remote && !current.id.empty()) {
        if (playing()) {
            waveform(y);
            y += 116;
        }
        y = lyricView(y);
    }
    return y + 15;
}
void draw() {
    hits.clear();
    bounds = {0, 0, Wd, Ht};
    rt->BeginDraw();
    rt->Clear(ColorF(0x000000));
    layout();
    if (!ink)
        check(rt->CreateSolidColorBrush(ColorF(paper), &ink));
    header();
    sidebar();
    footer();
    box({side + 8, top, Wd - side - 16, bottom - top}, panel, 9);
    bounds = {side + 8, top + 1, Wd - side - 16, bottom - top - 2};
    clip(bounds);
    float y = top + 25 - scroll;
    switch (page.page) {
    case Home:
        y = home(y);
        break;
    case Login:
    case Devices:
    case Settings:
        y = settings(y);
        break;
    case Equalizer:
        y = equalizer(y);
        break;
    case Now:
        y = nowView(y);
        break;
    default:
        y = table(y);
    }
    pop();
    bounds = {0, 0, Wd, Ht};
    endScroll = page.page == Login ? 0 : max(0.f, y + scroll - bottom + 2);
    if (scroll > endScroll) {
        scroll = endScroll;
        PostMessageW(wnd, WM_APP + 3, 0, 0);
    }
    if (endScroll > 0) {
        float range = bottom - top;
        float h = max(36.f, range * range / (range + endScroll));
        bar = {Wd - 18, top + scroll / endScroll * (range - h), 8, h};
        box(bar, bar.hot() ? 0x909090 : 0x535353, 4);
        hit(bar, [] {}, L"", {}, 3);
    }
    if (onName) {
        hits.clear();
        box({0, 0, Wd, Ht}, 0, 0, .75f);
        float x = Wd / 2 - 210, t = Ht / 2 - 115;
        box({x, t, 420, 230}, 0x1b1b1b, 12);
        text(promptTitle, {x + 25, t + 19, 375, 43}, 22, paper, 700);
        box({x + 25, t + 88, 370, 48}, grey, 6);
        ring({x + 25, t + 88, 370, 48}, accent, 6);
        button({x + 128, t + 163, 118, 41}, L"Отмена", [] { finishPrompt(false); });
        button({x + 260, t + 163, 135, 41}, L"Сохранить", [] { finishPrompt(true); }, accent, black);
    }
    if (note.size()) {
        float width = min(Wd - 70, 44 + note.size() * 8.4f);
        Box b{(Wd - width) / 2, bottom - 59, width, 43};
        box(b, paper, 7);
        text(note, {b.x + 12, b.y, width - 24, b.h}, 14, black, 600, 1);
    } else if (lastMove && GetTickCount64() - lastMove > 650 && !dragging) {
        auto hint = findHit(mx, my).help;
        if (hint.size()) {
            float w = hint.size() * 7.8f + 28;
            Box b{clamp(mx - w / 2, 5.f, Wd - w - 5), my < 70 ? my + 24 : my - 48, w, 30};
            box(b, 0x383838, 5);
            text(hint, b, 12.5f, paper, 600, 1);
        }
    }
    if (rt->EndDraw() == D2DERR_RECREATE_TARGET) {
        dropImages();
        screen.Reset();
        rt = nullptr;
        refresh();
    }
}
