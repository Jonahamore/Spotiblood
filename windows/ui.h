#pragma once
Box searchBox, inputBox, seekBox, volumeBox, bar;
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
    side = clamp(floor(Wd * .18f), 233.f, 298.f);
    L = side + 36;
    R = Wd - 36;
    C = R - L;
    bottom = Ht - 91;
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
    show(art(dpi <= 1.25f ? 5 : 6), logoBox);
    text(L"Spotiblood", {56, 10, 120, 40}, 19, paper, 800);
    hit({57, 10, 102, 44}, [] {
        if (page.page != Home)
            go({Home});
    });
    hit(logoBox, logoClick, L"", openSoundFolder);
    tool(side - 55, 32, 0xe76b, [] { travel(false); }, L"Назад", history.empty() ? 0x646464 : paper, 16);
    tool(side - 20, 32, 0xe76c, [] { travel(true); }, L"Вперёд", future.empty() ? 0x646464 : paper, 16);
    float x = side + 35;
    Box home{x - 22, 10, 44, 44};
    box(home, 0x351822, 22, .6f);
    liquid.polish(home, 22, .9f, motion.over(home));
    icon(0xe80f, x, 32, 21, page.page == Home ? paper : sub);
    hit(home, [] { go({Home}); }, L"Главная");
    Box b = searchBox;
    box(b, 0x21181b, 22);
    liquid.polish(b, 22, .83f, motion.over(b), false);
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
    Box rail{10, top, side - 10, bottom - top};
    shade(rail, 0x4c1727, 0x19131c, 21, false, .41f, .56f);
    liquid.polish(rail, 21, .82f);
    icon(0xe8f1, 36, top + 31, 21, paper);
    text(L"Медиатека", {56, top + 10, side - 100, 40}, 17, paper, 700);
    tool(side - 29, top + 31, 0xe710, addMenu, L"Создать плейлист Spotify", sub, 17);
    bounds = {8, top + 58, side - 8, bottom - top - 114};
    clip(bounds);
    float y = bounds.y - sideScroll;
    auto row = [&](Page p, int a, wchar_t glyph, Item t = Item{}) {
        W name = t.name.empty() ? labels[p] : t.name;
        Box z{16, y, side - 24, a >= 0 || t.id.size() ? 56.f : 41.f};
        if (y + z.h >= bounds.y && y < bottom - 54) {
            bool active = page.page == p && page.item.name == t.name;
            float focus = motion.over(z);
            if (active || focus > 0) {
                box(z, 0xff3051, 13, (active ? .15f : 0) + .1f * focus);
                liquid.polish(z, 13, (active ? .46f : 0) + .36f * focus, focus);
            }
            if (a >= 0 || t.id.size()) {
                Box img{25, y + 8, 40, 40};
                if (a >= 0) {
                    box(img, 0x482330, 12, .4f);
                    liquid.polish(img, 12, .73f);
                    icon(a == 0   ? 0xeb52
                         : a == 1 ? 0xe90b
                                  : 0xe823,
                         img.x + 20, img.y + 20, 19, a == 0 ? accent : 0xe1cbd1);
                } else
                    coverArt(t, img);
                text(name, {77, y + 5, side - 96, 24}, 14, active ? accent : paper, 600);
                W subtitle = p == Liked    ? L"Избранное"
                             : p == Queue  ? L"Дальше в Spotify"
                             : p == Recent ? L"История"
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
    row(Recent, 2, 0);
    row(Queue, 1, 0);
    box({26, y + 11, side - 44, 1}, 0x43282d);
    y += 23;
    row(Albums, -1, 0xe93c);
    row(Artists, -1, 0xe77b);
    row(Shows, -1, 0xe720);
    box({26, y + 11, side - 44, 1}, 0x43282d);
    y += 23;
    row(Playlists, -1, 0xe8fd);
    for (auto &t : remoteLists)
        row(Collection, -1, 0, t);
    if (remoteLists.empty()) {
        Box z{27, y + 8, side - 48, 34};
        text(L"+   Создать плейлист", z, 14, z.hot() ? paper : sub, 600);
        hit(z, [] { createList(); });
        y += 50;
    }
    sideEnd = max(0.f, y + sideScroll - bounds.y - bounds.h + 8);
    pop();
    bounds = {0, 0, Wd, Ht};
    box({26, bottom - 54, side - 44, 1}, 0x43282d);
    Box d{18, bottom - 49, side - 26, 44};
    if (d.hot())
        box(d, grey, 6);
    icon(0xe7f8, 42, bottom - 27, 18, remote ? accent : sub);
    text(useSDK     ? L"Этот компьютер"
         : preferPC ? (soloState == SoloState::Ready ? L"Spotiblood · этот ПК" : L"Подключить звук")
         : remote && device.size() ? device
                                   : L"Устройства",
         {65, bottom - 49, side - 105, 44}, 13, remote ? accent : sub, 600);
    icon(0xe70d, side - 27, bottom - 27, 12);
    hit(d, [] { go({Devices}); }, L"Устройства");
}
void footer() {
    Box deck{10, bottom + 9, Wd - 20, Ht - bottom - 19};
    shade(deck, 0x452834, 0x241922, 23, false, .44f, .65f);
    glow(Wd * .46f, bottom + 45, Wd * .23f, 34, 0xf20f3b, .17f);
    glow(Wd * .185f, bottom + 50, 138, 32, 0xc52344, .28f);
    glow(Wd * .81f, bottom + 42, 110, 30, 0xa54a61, .2f);
    liquid.polish(deck, 23, 1);
    float y = bottom + 35, m = Wd / 2;
    Box area{16, bottom + 13, Wd * .24f, 66};
    if (current.id.empty()) {
        Box spot{22, bottom + 19, 52, 52};
        box(spot, 0x320e1c, 15, .6f);
        liquid.polish(spot, 15, .83f);
        icon(0xe8d6, 48, bottom + 45, 22, paper);
    } else
        coverArt(current, {22, bottom + 19, 52, 52}, 9);
    if (current.id.empty()) {
        text(L"Ничего не играет", {89, y - 10, area.w - 70, 23}, 14, paper, 600);
        text(online ? L"Найти трек" : L"Войти в Spotify", {89, y + 13, area.w - 70, 22}, 13,
             area.hot() ? paper : sub);
        hit(area, [] {
            if (online)
                go({Search});
            else
                loginClick();
        });
    } else {
        text(current.name, {89, y - 10, area.w - 103, 23}, 14, paper, 600);
        text(current.by, {89, y + 13, area.w - 103, 22}, 13, sub);
        hit(area, [] { go({Now}); }, L"Сейчас играет", [] { itemMenu(current); });
        tool(
            area.x + area.w - 8, y + 12, liked(current) ? 0xeb52 : 0xeb51, [] { like(current); }, L"В любимые",
            liked(current) ? accent : sub);
    }
    bool sh = rShuffle;
    int rep = rRepeat;
    tool(m - 94, y, 0xe8b1, shuffleMode, L"Перемешать · S", sh ? accent : sub, 17);
    tool(
        m - 49, y, 0xe892, [] { skip(-1); }, positionMs >= 3000 ? L"В начало трека" : L"Предыдущий трек", paper,
        18);
    Box p{m - 19, y - 19, 38, 38};
    glow(m, y, 41, 37, 0xff002f, .55f);
    float pr = 16.5f + motion.over(p) * 2 - motion.push(p) * 2;
    Box play{m - pr, y - pr, 2 * pr, 2 * pr};
    shade(play, 0xff3457, 0xe40026, pr);
    liquid.polish(play, pr, 1, motion.over(p));
    playIcon(m, y, 17, paper, playing());
    hit(p, toggle, L"Пауза / воспроизведение · Пробел");
    tool(m + 49, y, 0xe893, [] { skip(1); }, L"Следующий", paper, 18);
    tool(m + 94, y, rep == 2 ? 0xe8ed : 0xe8ee, repeatMode, L"Повтор · R", rep ? accent : sub, 17);
    if (sh)
        circle(m - 94, y + 15, 2, accent);
    if (rep)
        circle(m + 94, y + 15, 2, accent);
    float bw = min(465.f, Wd * .337f);
    seekBox = {m - bw / 2, y + 18, bw, 18};
    int ms = dragging == 1 ? seekPreview : positionMs.load();
    text(tmstr(ms), {seekBox.x - 56, y + 14, 46, 25}, 12, sub, 400, 2);
    text(tmstr(lengthMs), {m + bw / 2 + 10, y + 14, 52, 25}, 12, sub);
    auto slider = [](Box b, float v, int id) {
        bool hot = b.hot() || dragging == id;
        box({b.x, b.y + 7, b.w, 4}, paper, 2, .25f);
        box({b.x, b.y + 7, b.w * v, 4}, hot ? 0xff6275 : accent, 2);
        circle(b.x + b.w * v, b.y + 9, hot ? 6.f : 5.f, hot ? paper : accent);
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
        X - 129, bottom + 47, 0xe768, [] { go({Now}); }, L"Сейчас играет · P", page.page == Now ? accent : sub,
        17);
}
float home(float y) {
    float h = clamp(C * .231f, 189.f, 306.f);
    Box hero{L, y, C, h};
    box(hero, 0x1a0408, 20);
    auto sheet = art(7);
    float ww = min(C * .657f, h * 3.16f), xx = R - ww;
    Box record{xx, y + 2, ww - 3, h - 4};
    roundedImage(sheet, record, 18, 372);
    shade({xx, y + 1, ww * .37f, h - 2}, 0x1a0408, 0x1a0408, 0, true, 1, 0);
    glow(L + C * .31f, y + h * .91f, C * .3f, h * .7f, 0x8c0717, .17f);
    liquid.polish(hero, 20, .67f);
    float x = L + clamp(C * .038f, 24.f, 48.f), s = y + h / 2;
    bool compactUI = C < 760;
    text(L"S P O T I B L O O D    /    W I N D O W S", {x, s - 76, C * .48f, 21}, 10.5f, 0xf49aa5, 600);
    text(L"Твоя музыка", {x - 2, s - 54, C * .56f, 56}, clamp(C * .047f, 31.f, 55.f), paper, 900);
    text(online ? L"Выбери трек, а мы подберём похожие" : L"Войди в Spotify, чтобы начать слушать",
         {x, s + 1, C * .5f, 27}, compactUI ? 13.f : 15.f, 0xc7b0b4, 500);
    float bw = compactUI ? 145.f : 158.f;
    if (!online)
        button(
            {x, s + 40, bw, 38}, compactUI ? L"Войти в Spotify" : L"Подключить Spotify", [] { loginClick(); },
            accent, black);
    else if (useSDK && !streamPermission)
        button({x, s + 40, bw, 38}, L"Войти для звука", loginClick, accent, black);
    else
        button({x, s + 40, bw, 38}, L"Любимые треки", [] { go({Liked}); }, accent, black);
    if (online)
        button({x + bw + 12, s + 40, 112, 38}, L"Поиск", [] { go({Search}); }, 0);
    y += h + 17;
    text(L"Быстрый доступ", {L, y, C, 33}, 18, paper, 800);
    y += 40;
    float gap = clamp(C * .014f, 9.f, 17.f), sz = (C - 4 * gap) / 5, hh = clamp(sz * .83f, 130.f, 179.f);
    const Page shortcuts[] = {Liked, Albums, Recent, Queue, Now};
    const W caption[] = {L"Избранное", L"Медиатека", L"История", L"На очереди", L"Плеер"};
    const float centers[] = {134, 369, 593, 828, 1070};
    for (int i = 0; i < 5; ++i) {
        float left = L + i * (sz + gap);
        Box b{left, y, sz, hh};
        constexpr Color ruby = 0x290d13;
        float focus = motion.over(b);
        auto target = b;
        b.y -= focus * 3 - motion.push(b) * 2;
        box(b, ruby, 19, .93f);
        float iw = min(sz - 10, (hh - 55) * 1.31f), ih = iw * .78f;
        float cx = left + sz / 2 + focus * clamp(mx - left - sz / 2, -sz * .5f, sz * .5f) * .04f;
        Box area{cx - iw / 2, b.y + 4, iw, ih};
        auto bounds = RectF(centers[i] - 114, 381, centers[i] + 114, 559);
        rt->DrawBitmap(sheet.Get(), area.rect(), 1, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR, bounds);
        shade({area.x, area.y, iw, 13}, ruby, ruby, 0, false, 1, 0);
        shade({area.x, area.y + ih - 15, iw, 15}, ruby, ruby, 0, false, 0, 1);
        shade({area.x, area.y, 16, ih}, ruby, ruby, 0, true, 1, 0);
        shade({area.x + iw - 16, area.y, 16, ih}, ruby, ruby, 0, true, 0, 1);
        shade(b, 0xa82a42, 0x6b465b, 19, true, .095f, .18f);
        glow(cx, b.y + ih * .65f, sz * .49f, ih * .65f, 0xff1431, .11f + .16f * focus);
        liquid.polish(b, 19, 1, focus);
        text(labels[shortcuts[i]], {left + 12, b.y + hh - 48, sz - 16, 24}, C < 740 ? 12.f : 14.f, paper, 600);
        text(caption[i], {left + 12, b.y + hh - 25, sz - 14, 19}, C < 740 ? 10.5f : 12.f, sub);
        hit(target, [dest = shortcuts[i]] { go({dest}); });
    }
    y += hh + 18;
    auto shelf = [&](W name, const List &data) {
        text(name, {L, y, C, 32}, 18, paper, 800);
        y += 40;
        int count = min((int)data.size(), 6);
        int cols = C < 710 ? 2 : 3;
        float width = (C - gap * (cols - 1)) / cols;
        for (int i = 0; i < count; i++) {
            auto &t = data[i];
            Box b{L + (i % cols) * (width + gap), y + (i / cols) * 77.f, width, 68};
            glass(b, b.hot());
            coverArt(t, {b.x + 10, b.y + 10, 48, 48}, 6);
            text(t.name, {b.x + 69, b.y + 9, width - 79, 24}, 14, paper, 600);
            text(t.by, {b.x + 69, b.y + 33, width - 79, 23}, 13, sub);
            hit(b, [i, items = &data] { playRows(*items, i); }, L"", [t] { itemMenu(t); });
        }
        y += ((count + cols - 1) / cols) * 77 + 14;
    };
    if (!mixResults.empty())
        shelf(L"Умный микс  /  Похожие треки", mixResults);
    if (!remoteRecent.empty())
        shelf(L"Недавно в Spotify", remoteRecent);
    if (!remoteLists.empty())
        shelf(L"Твои плейлисты", remoteLists);
    if (mixResults.empty() && remoteRecent.empty() && remoteLists.empty()) {
        text(L"Умный микс", {L, y, C, 32}, 18, paper, 800);
        y += 38;
        Box mix{L, y, C, 68};
        glass(mix, mix.hot());
        icon(0xe721, L + 31, y + 34, 22, accent);
        text(L"Начни с одной песни", {L + 56, y + 8, C - 100, 25}, 15, paper, 700);
        text(L"Spotiblood подберёт до 15 треков по исполнителю и жанру.", {L + 56, y + 32, C - 100, 23}, 13,
             sub);
        icon(0xe76c, R - 27, y + 34, 15);
        hit(mix, [] {
            if (online)
                go({Search});
            else
                loginClick();
        });
        y += 86;
    }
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
            glass({L, y, size, size});
            show(art(6), {L + 8, y + 8, size - 16, size - 16});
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
        y = heading(y, L"Устройства", L"Выбери устройство для воспроизведения Spotify.");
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
    y += 75;
    Box trayRow{L - 10, y - 12, C + 20, 78};
    glass(trayRow, trayRow.hot());
    text(L"Продолжать воспроизведение после закрытия окна", {L, y, C - 76, 27}, C < 675 ? 15.f : 17.f, paper,
         700);
    text(closeToTray ? L"Крестик сворачивает плеер в трей. Для выхода нажми правой кнопкой на значок."
                     : L"Крестик закрывает Spotiblood и останавливает музыку.",
         {L, y + 28, C - 72, 26}, C < 700 ? 12.f : 13.f, sub);
    float sx = R - 52;
    if (closeToTray)
        glow(sx + 25, y + 26, 48, 32, 0xf01138, .3f);
    box({sx, y + 12, 50, 28},
        closeToTray ? (trayRow.hot() ? 0xff3554 : accent) : (trayRow.hot() ? 0x747474 : 0x505050), 14);
    liquid.polish({sx, y + 12, 50, 28}, 14, .92f);
    float t = motion.remaining(motion.switched, 190);
    circle(sx + 14 + 22 * (closeToTray ? 1.f - t : t), y + 26, 10, paper);
    hit(
        trayRow,
        [] {
            closeToTray = !closeToTray;
            motion.switched = motion.play(190);
            try {
                save();
            } catch (...) {
                closeToTray = !closeToTray;
                throw;
            }
            refresh();
        },
        L"Работа в фоне");
    y += 99;
    glass({L - 10, y - 13, C + 20, 243});
    text(L"Звук на этом ПК", {L, y, C, 35}, 20, paper, 800);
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
    y += 78;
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
            button({L + 217, y, 204, 39}, L"Выбрать soloist.exe", [] { pickSoloist(); });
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
            button({L + 204, y, 180, 34}, L"Сменить файл", [] { pickSoloist(); }, grey, paper, 13);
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
    glass({L - 10, y - 12, C + 20, 192});
    text(L"Управление", {L, y, C, 34}, 20, paper, 700);
    y += 45;
    const W hotkeys[] = {
        L"Пробел", L"Ctrl + ← / →", L"← / →", L"Ctrl + 1", L"Ctrl + L", L"Ctrl + N", L"Q", L"M", L"P"};
    const W shortcuts[] = {L"Пуск и пауза",   L"Смена трека", L"5 секунд",  L"Главная",      L"Поиск",
                           L"Новый плейлист", L"Очередь",     L"Без звука", L"Сейчас играет"};
    for (int i = 0; i < 9; ++i) {
        float cell = C / 3, xx = L + cell * (i % 3), yy = y + 34 * (i / 3),
              ww = i >= 6   ? 29.f
                   : i == 1 ? 95.f
                            : 69.f;
        box({xx, yy, ww, 25}, 0x421a22, 6);
        ring({xx, yy, ww, 25}, 0x743341, 6);
        text(hotkeys[i], {xx, yy, ww, 25}, 13, paper, 600, 1);
        text(shortcuts[i], {xx + ww + 9, yy, cell - ww - 11, 25}, C < 675 ? 12.f : 13.f, sub);
    }
    y += 116;
    y += 32;
    text(L"Spotiblood для Windows   ·   0.6.2   ·   Неофициальный клиент", {L, y, C, 31}, 14, sub);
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
float table(float y) {
    bool detail = page.page == Collection;
    W name = detail ? page.item.name : labels[page.page];
    if (page.page == Search) {
        name = page.query.empty() ? L"Поиск" : L"Поиск  /  " + page.query;
    }
    if (detail) {
        coverArt(page.item, {L, y, 104, 104});
        text(page.item.by.empty() ? L"Spotify" : page.item.by, {L + 124, y + 11, C - 124, 24}, 14, sub);
        text(name, {L + 123, y + 35, C - 176, 56}, 32, paper, 900);
        tool(R - 25, y + 59, 0xe712, [] { itemMenu(page.item); }, L"Действия");
        y += 125;
    } else if (page.page == Liked) {
        float dw = min(525.f, C * .52f);
        show(art(8), {R - dw + 20, y - 25, dw, dw * .328f});
        text(name, {L, y + 7, C * .68f, 65}, clamp(C * .046f, 32.f, 48.f), paper, 900);
        y += 92;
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
    bool canPlay = !rows.empty() && rows[0].song();
    float x = L;
    if (canPlay) {
        Box b{x, y, 44, 44};
        glow(x + 22, y + 22, 49, 43, 0xef0029, .48f);
        circle(x + 22, y + 22, b.hot() ? 24.f : 22.f, accent);
        playIcon(x + 22, y + 22, 19, paper);
        hit(b, [] { playRows(rows, 0); }, L"Слушать");
        x += 60;
    }
    if (page.page == Search && online && mode <= 1) {
        button(
            {x, y + 3, 198, 38}, smartMix ? L"Умный микс  ·  Вкл" : L"Умный микс  ·  Выкл",
            [] {
                cancelMix();
                smartMix = !smartMix;
                save();
                refresh();
            },
            smartMix ? accent : grey, paper, 13);
        if (smartMix)
            button(
                {x + 209, y + 3, 178, 38}, mixStyle.empty() ? L"Жанр  ·  Авто" : mixStyle,
                [] {
                    Menu menu;
                    for (auto &tag : mixStyles)
                        menu.add(tag.empty() ? L"Авто" : tag, [tag] {
                            cancelMix();
                            mixStyle = tag;
                            save();
                            refresh();
                        });
                    menu.show();
                },
                grey, paper, 13);
    } else if (!online)
        button({x, y + 3, 210, 39}, L"Подключить Spotify", loginClick, accent, black);
    else if (page.page == Playlists)
        button({x, y + 3, 202, 39}, L"Создать плейлист", addMenu, accent, black);
    else
        text(loading ? L"Загрузка…" : L"В списке · " + to_wstring(rows.size()), {x, y, C - 150, 44}, 14, sub);
    tool(R - 21, y + 22, 0xe72c, [] { loadView(); }, L"Обновить", sub, 17);
    y += 65;
    if (rows.empty()) {
        W msg = loading               ? L"Загрузка…"
                : !problem.empty()    ? problem
                : !online             ? L"Войди, чтобы увидеть свою медиатеку Spotify."
                : page.page == Liked  ? L"Нажми на сердце рядом с треком, чтобы сохранить его."
                : page.page == Search ? (page.query.empty() ? L"Введи название трека, альбома или исполнителя."
                                                            : L"Совпадений нет.")
                : page.page == Queue  ? L"Добавь треки через меню правой кнопки мыши."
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
    box({L, y + 36, C, 1}, 0x41282d);
    y += 44;
    int first = max(0, (int)((top - y) / 58));
    for (int i = first; i < (int)rows.size() && y + 58 * i < bottom; i++) {
        auto &t = rows[i];
        float yy = y + 58 * i;
        Box b{L, yy, C, 56};
        bool active = t.id == current.id;
        float focus = motion.over(b);
        if (active || focus > 0) {
            box(b, 0xff3556, 14, .07f * focus + (active ? .12f : 0));
            liquid.polish(b, 14, .32f + .23f * focus, focus * .7f);
        }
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
float nowView(float y) {
    y = heading(y, L"Сейчас играет", remote && !device.empty() ? device : L"Spotify");
    float s = min(C * .42f, 320.f), x = L + s + 33;
    coverArt(current, {L, y, s, s}, 8);
    text(current.name.empty() ? L"Ничего не играет" : current.name, {x, y + 25, R - x, 52}, 29, paper, 800);
    text(current.by, {x, y + 80, R - x, 35}, 20, sub, 600);
    text(current.album, {x, y + 117, R - x, 32}, 15, sub);
    if (current.song())
        button({x, y + 175, 181, 41}, L"Меню трека", [] { itemMenu(current); });
    else
        button(
            {x, y + 165, 181, 41}, online ? L"Найти трек" : L"Войти в Spotify",
            [] {
                if (online)
                    go({Search});
                else
                    loginClick();
            },
            accent);
    return y + max(s, 220.f) + 38;
}
void draw() {
    hits.clear();
    bounds = {0, 0, Wd, Ht};
    rt->BeginDraw();
    motion.now = GetTickCount64();
    rt->Clear(ColorF(0x09060b));
    layout();
    if (!ink)
        check(rt->CreateSolidColorBrush(ColorF(paper), &ink));
    backdrop();
    header();
    sidebar();
    footer();
    Box pane{side + 10, top, Wd - side - 21, bottom - top};
    shade(pane, 0x210c16, 0x120d14, 21, false, .5f, .54f);
    clip(pane);
    glow(Wd * .78f, top + 162, C * .47f, 278, 0x930416, page.page == Settings ? .29f : .19f);
    if (page.page == Settings) {
        for (int k = 0; k < 6; ++k) {
            float old = 0;
            for (int j = 0; j <= 92; ++j) {
                float q = j / 92.f,
                      cy = top + 310 - scroll + (float)sin(q * 15 + k * .18f) * (32 + 34 * q) + k * 4;
                if (j)
                    stroke(pane.x + pane.w * (q - 1 / 92.f), old, pane.x + pane.w * q, cy,
                           0x361018 + k * 0x030001, 1);
                old = cy;
            }
        }
    }
    pop();
    liquid.polish(pane, 21, .56f, 0, false);
    bounds = {side + 8, top + 1, Wd - side - 16, bottom - top - 2};
    clip(bounds);
    float rise = page.page == Login ? 0.f : roundf(motion.entry() * 14);
    float y = top + 25 - scroll + rise;
    switch (page.page) {
    case Home:
        y = home(y);
        break;
    case Login:
    case Devices:
    case Settings:
        y = settings(y);
        break;
    case Now:
        y = nowView(y);
        break;
    default:
        y = table(y);
    }
    pop();
    bounds = {0, 0, Wd, Ht};
    endScroll = page.page == Login ? 0 : max(0.f, y + scroll - bottom + 2 - rise);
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
        box({x, t, 420, 230}, 0x26131c, 22);
        liquid.polish({x, t, 420, 230}, 22);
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
    if (!IsZoomed(wnd))
        liquid.polish({.9f, .9f, Wd - 1.8f, Ht - 1.8f}, 19, .6f, 0, false);
    if (rt->EndDraw() == D2DERR_RECREATE_TARGET) {
        dropImages();
        screen.Reset();
        rt = nullptr;
        refresh();
    }
}
