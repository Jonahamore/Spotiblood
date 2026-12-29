#pragma once
// A normal close hides only the main window. The audio worker, SDK and timer
// continue to use the same HWND until an explicit quit or Windows shutdown.
constexpr UINT trayCallback = WM_APP + 17, showPlayerMessage = WM_APP + 18;
constexpr UINT trayId = 1;
bool inTray = false, trayV4 = false;
UINT taskbarCreated = 0;
NOTIFYICONDATAW trayData() {
    NOTIFYICONDATAW n{};
    n.cbSize = sizeof n;
    n.hWnd = wnd;
    n.uID = trayId;
    return n;
}
bool addTrayIcon() {
    auto n = trayData();
    n.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP | NIF_SHOWTIP;
    n.uCallbackMessage = trayCallback;
    n.hIcon = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1));
    wcscpy_s(n.szTip, L"Spotiblood");
    if (!Shell_NotifyIconW(NIM_ADD, &n) && !Shell_NotifyIconW(NIM_MODIFY, &n))
        return false;
    n.uVersion = NOTIFYICON_VERSION_4;
    trayV4 = Shell_NotifyIconW(NIM_SETVERSION, &n) != FALSE;
    inTray = true;
    return true;
}
void removeTrayIcon() {
    if (!inTray)
        return;
    inTray = false;
    auto n = trayData();
    Shell_NotifyIconW(NIM_DELETE, &n);
}
void showPlayer() {
    removeTrayIcon();
    ShowWindow(wnd, IsIconic(wnd) ? SW_RESTORE : SW_SHOW);
    if (!testing)
        SetForegroundWindow(wnd);
    refresh();
}
void exitPlayer() {
    try {
        save();
    } catch (...) {
        showPlayer();
        if (MessageBoxW(wnd, L"Не удалось сохранить настройки. Всё равно выйти?", L"Spotiblood",
                        MB_YESNO | MB_ICONWARNING) != IDYES)
            return;
    }
    DestroyWindow(wnd);
}
void closePlayerWindow() {
    if (!closeToTray) {
        exitPlayer();
        return;
    }
    if (inTray)
        return;
    save();
    if (!addTrayIcon()) {
        tell(L"Значок в трее недоступен. Чтобы выйти, отключи фоновый режим в настройках.");
        return;
    }
    ShowWindow(wnd, SW_HIDE);
}
enum TrayAction { TrayOpen = 1, TrayToggle, TrayPrevious, TrayNext, TrayExit };
void trayAction(UINT cmd) {
    switch (cmd) {
    case TrayOpen:
        showPlayer();
        break;
    case TrayToggle:
        toggle();
        break;
    case TrayPrevious:
        skip(-1);
        break;
    case TrayNext:
        skip(1);
        break;
    case TrayExit:
        exitPlayer();
        break;
    }
}
void trayEvent(WPARAM w, LPARAM l) {
    if (!inTray || (trayV4 ? HIWORD(l) : UINT(w)) != trayId)
        return;
    UINT event = LOWORD(l);
    if (event == NIN_SELECT || event == NIN_KEYSELECT || event == WM_LBUTTONUP) {
        showPlayer();
        return;
    }
    if (event != (trayV4 ? WM_CONTEXTMENU : WM_RBUTTONUP))
        return;
    POINT p{GET_X_LPARAM(w), GET_Y_LPARAM(w)};
    if (!trayV4 || (p.x == -1 && p.y == -1))
        GetCursorPos(&p);
    HMENU menu = CreatePopupMenu();
    if (!menu)
        return;
    AppendMenuW(menu, MF_STRING, TrayOpen, L"Открыть Spotiblood");
    SetMenuDefaultItem(menu, TrayOpen, FALSE);
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    UINT flags = MF_STRING | (current.id.empty() ? MF_GRAYED : MF_ENABLED);
    AppendMenuW(menu, flags, TrayToggle, playing() ? L"Пауза" : L"Воспроизвести");
    AppendMenuW(menu, flags, TrayPrevious, L"Предыдущий трек");
    AppendMenuW(menu, flags, TrayNext, L"Следующий трек");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, TrayExit, L"Выход");
    SetForegroundWindow(wnd);
    UINT cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_BOTTOMALIGN | TPM_RIGHTALIGN, p.x,
                              p.y, 0, wnd, nullptr);
    DestroyMenu(menu);
    PostMessageW(wnd, WM_NULL, 0, 0);
    if (inTray)
        trayAction(cmd);
}
