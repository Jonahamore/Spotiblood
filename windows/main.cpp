#include "base.h"
#include "spotify.h"
#include "webplayer.h"
#include "app.h"
#include "draw.h"
#include "actions.h"
#include "logo.h"
#include "ui.h"
#include <windowsx.h>
#include "tray.h"
bool updateTransport(HWND, const W &, const W &, const W &, bool) noexcept;
WNDPROC origEdit;
HBRUSH editBrush;
HFONT editFont;
bool changing = false, pressed = false, hoverSent = false;
float grabOffset = 0;
void animatePage() {
    motion.pageChange();
}
// Keep native resize and snap handling. Windows owns the region after SetWindowRgn.
void roundWindow(HWND h, int width, int height, bool maximized) {
    static int lastWidth = -1, lastHeight = -1, lastD = -1;
    int d = maximized ? 0 : int(40 * dpi + .5f);
    if (width <= 0 || height <= 0 || (width == lastWidth && height == lastHeight && d == lastD))
        return;
    lastWidth = width;
    lastHeight = height;
    lastD = d;
    HRGN region = d ? CreateRoundRectRgn(0, 0, width + 1, height + 1, d, d) : nullptr;
    if (!SetWindowRgn(h, region, TRUE) && region)
        DeleteObject(region);
}

ULONGLONG searchDue = 0;
void setupInput(W value, bool focus) {
    if (!edit)
        return;
    changing = true;
    searchDue = 0;
    SetWindowTextW(edit, value.c_str());
    layout();
    ShowWindow(edit, focus || !value.empty() || (page.page == Login && !simpleLogin()) ? SW_SHOW : SW_HIDE);
    SetFocus(focus ? edit : wnd);
    if (focus)
        SendMessageW(edit, EM_SETSEL, 0, -1);
    changing = false;
    refresh();
}
void doSearch() {
    searchDue = 0;
    if (page.page == Login || onName)
        return;
    bool active = GetFocus() == edit;
    if (page.page != Search) {
        animatePage();
        history.push_back(page);
        future.clear();
        mode = 0;
    }
    page = {Search, {}, query};
    scroll = 0;
    loadView();
    if (active)
        SetFocus(edit);
}
LRESULT CALLBACK editProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_KEYDOWN) {
        if (w == 'A' && GetKeyState(VK_CONTROL) < 0) {
            SendMessageW(h, EM_SETSEL, 0, -1);
            return 0;
        }
        if (w == VK_RETURN || w == VK_ESCAPE) {
            if (h == nameEdit)
                finishPrompt(w == VK_RETURN);
            else if (w == VK_ESCAPE) {
                if (page.page == Login)
                    travel(false);
                else {
                    SetFocus(wnd);
                    if (page.page == Search)
                        travel(false);
                }
            } else if (page.page == Login)
                signIn();
            else {
                doSearch();
                SetFocus(wnd);
            }
            return 0;
        }
    }
    if (m == WM_CHAR && (w == 13 || w == 27 || w == 1))
        return 0;
    if (m == WM_KILLFOCUS && h == edit && !changing && query.empty() && page.page != Login)
        ShowWindow(edit, SW_HIDE);
    if (m == WM_SETFOCUS || m == WM_KILLFOCUS)
        refresh();
    return CallWindowProcW(origEdit, h, m, w, l);
}
void setFont() {
    HFONT old = editFont;
    editFont = CreateFontW(-int(15 * dpi), 0, 0, 0, 400, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0,
                           CLEARTYPE_QUALITY, 0, L"Segoe UI");
    for (HWND h : {edit, nameEdit})
        SendMessageW(h, WM_SETFONT, (WPARAM)editFont, TRUE);
    if (old)
        DeleteObject(old);
}
void key(UINT k) {
    if (onName) {
        if (k == VK_ESCAPE)
            finishPrompt(false);
        return;
    }
    bool ctrl = GetKeyState(VK_CONTROL) < 0;
    if ((k == 'L' && ctrl) || k == VK_OEM_2 || (k == 'F' && ctrl)) {
        if (page.page == Login)
            go({Search});
        else
            setupInput(query, true);
        return;
    }
    if (ctrl) {
        if (k == 'N')
            createList();
        if (k == '1')
            go({Home});
        if (k == '3')
            go({Liked});
        if (k == '4')
            go({Recent});
        if (k == VK_RIGHT)
            skip(1);
        if (k == VK_LEFT)
            skip(-1);
        if (k == VK_UP)
            setVol(vol() + 5);
        if (k == VK_DOWN)
            setVol(vol() - 5);
        return;
    }
    switch (k) {
    case VK_SPACE:
    case VK_MEDIA_PLAY_PAUSE:
        toggle();
        break;
    case VK_MEDIA_NEXT_TRACK:
        skip(1);
        break;
    case VK_MEDIA_PREV_TRACK:
        skip(-1);
        break;
    case VK_LEFT:
        seekTo(positionMs - 5000);
        break;
    case VK_RIGHT:
        seekTo(positionMs + 5000);
        break;
    case 'Q':
        go({Queue});
        break;
    case 'P':
        go({Now});
        break;
    case 'R':
        repeatMode();
        break;
    case 'M':
        mute();
        break;
    case 'S':
        shuffleMode();
        break;
    case VK_ESCAPE:
    case VK_BACK:
        travel(false);
        break;
    case VK_HOME:
        scroll = 0;
        break;
    case VK_END:
        scroll = endScroll;
        break;
    case VK_NEXT:
    case VK_PRIOR:
    case VK_DOWN:
    case VK_UP:
        scroll = clamp(scroll + (k == VK_NEXT    ? 405.f
                                 : k == VK_PRIOR ? -405.f
                                 : k == VK_DOWN  ? 58.f
                                                 : -58.f),
                       0.f, endScroll);
        break;
    }
    refresh();
}
void drag(bool done) {
    if (dragging == 1) {
        seekPreview = int(lengthMs * clamp((mx - seekBox.x) / seekBox.w, 0.f, 1.f));
        if (done)
            seekTo(seekPreview);
    }
    if (dragging == 2)
        setVol((int)round(100 * clamp((mx - volumeBox.x) / volumeBox.w, 0.f, 1.f)), done);
    if (dragging == 3)
        scroll = clamp((my - top - grabOffset) / (bottom - top - bar.h), 0.f, 1.f) * endScroll;
    refresh();
}
void tick() {
    auto now = GetTickCount64();
    updateTransport(wnd, current.id, current.name, current.by, playing());
    if (searchDue && now >= searchDue)
        doSearch();
    if (note.size() && now > until) {
        note.clear();
        refresh();
    }
    if (lastMove && !hoverSent && now - lastMove > 650) {
        hoverSent = true;
        if (findHit(mx, my).help.size())
            refresh();
    }
    soloTick(now);
    sdkTick(now);
    if (remote && running && !useSDK) {
        int ms = positionMs + (int)(now - lastTick);
        lastTick = now;
        if (lengthMs && ms >= lengthMs && positionMs < lengthMs)
            nextPoll = now + 900;
        positionMs = lengthMs ? min(ms, lengthMs.load()) : ms;
    }
    if (online && now >= nextPoll && !fetching && !testing)
        poll();
    if (playing() && !inTray && !IsIconic(wnd)) {
        static int last = -1;
        int sec = positionMs / 500;
        if (last != sec) {
            refresh();
            last = sec;
        }
    }
}
LRESULT handle(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (taskbarCreated && m == taskbarCreated && inTray) {
        if (!addTrayIcon())
            showPlayer();
        return 0;
    }
    switch (m) {
    case showPlayerMessage:
        showPlayer();
        return 0;
    case trayCallback:
        trayEvent(w, l);
        return 0;
    case WM_CREATE: {
        wnd = h;
        motion.preference();
        taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
        dpi = GetDpiForWindow(h) / 96.f;
        editBrush = CreateSolidBrush(RGB(33, 24, 27));
        auto make = [h]() {
            return CreateWindowExW(0, L"EDIT", nullptr, WS_CHILD | ES_AUTOHSCROLL, 0, 0, 200, 24, h, nullptr,
                                   GetModuleHandleW(nullptr), nullptr);
        };
        edit = make();
        nameEdit = make();
        origEdit = (WNDPROC)SetWindowLongPtrW(edit, GWLP_WNDPROC, (LONG_PTR)editProc);
        SetWindowLongPtrW(nameEdit, GWLP_WNDPROC, (LONG_PTR)editProc);
        SendMessageW(edit, EM_SETLIMITTEXT, 255, 0);
        SendMessageW(nameEdit, EM_SETLIMITTEXT, 120, 0);
        setFont();
        SetTimer(h, 1, 100, nullptr);
        return 0;
    }
    case WM_GETMINMAXINFO: {
        auto p = (MINMAXINFO *)l;
        float scale = GetDpiForWindow(h) / 96.f;
        p->ptMinTrackSize = {LONG(924 * scale), LONG(645 * scale)};
        MONITORINFO mi{sizeof mi};
        if (GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), &mi)) {
            auto r = mi.rcWork;
            p->ptMaxPosition = {r.left - mi.rcMonitor.left, r.top - mi.rcMonitor.top};
            p->ptMaxSize = {r.right - r.left, r.bottom - r.top};
        }
        return 0;
    }
    case WM_NCCALCSIZE:
        return 0;
    case WM_NCHITTEST: {
        POINT p{GET_X_LPARAM(l), GET_Y_LPARAM(l)};
        ScreenToClient(h, &p);
        float x = p.x / dpi, y = p.y / dpi;
        if (!IsZoomed(h)) {
            if (y < 5)
                return x < 8 ? HTTOPLEFT : x > Wd - 8 ? HTTOPRIGHT : HTTOP;
            if (y >= Ht - 5)
                return x < 8 ? HTBOTTOMLEFT : x > Wd - 8 ? HTBOTTOMRIGHT : HTBOTTOM;
            if (x < 5)
                return HTLEFT;
            if (x >= Wd - 5)
                return HTRIGHT;
        }
        if (!onName && y < top && !findHit(x, y).click)
            return HTCAPTION;
        return HTCLIENT;
    }
    case WM_DPICHANGED: {
        dpi = HIWORD(w) / 96.f;
        auto r = (RECT *)l;
        if (screen)
            screen->SetDpi(96 * dpi, 96 * dpi);
        setFont();
        SetWindowPos(h, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER);
        return 0;
    }
    case WM_SETTINGCHANGE:
        motion.preference();
        refresh();
        break;
    case WM_ACTIVATE:
        if (LOWORD(w) == WA_INACTIVE)
            logoClicks = {};
        break;
    case WM_RBUTTONDOWN:
    case WM_MBUTTONDOWN:
    case WM_NCLBUTTONDOWN:
        logoClicks = {};
        break;
    case WM_SHOWWINDOW:
        if (!w) {
            logoClicks = {};
            motion.stop();
            if (inTray) {
                dropImages();
                screen.Reset();
                rt = nullptr;
            }
        }
        break;
    case WM_SIZE:
        if (w == SIZE_MINIMIZED)
            motion.stop();
        if (w != SIZE_MINIMIZED) {
            Wd = LOWORD(l) / dpi;
            Ht = HIWORD(l) / dpi;
            if (screen)
                screen->Resize(SizeU(LOWORD(l), HIWORD(l)));
            if (edit)
                layout();
            roundWindow(h, LOWORD(l), HIWORD(l), w == SIZE_MAXIMIZED);
            refresh();
        }
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        BeginPaint(h, &ps);
        if (!inTray && !IsIconic(h)) {
            if (!screen) {
                RECT r{};
                GetClientRect(h, &r);
                auto props =
                    RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE, PixelFormat(), dpi * 96, dpi * 96);
                check(fac->CreateHwndRenderTarget(
                    props, HwndRenderTargetProperties(h, SizeU(max(1L, r.right), max(1L, r.bottom))), &screen));
                rt = screen.Get();
            }
            draw();
        }
        EndPaint(h, &ps);
        return 0;
    }
    case WM_CTLCOLOREDIT:
        SetTextColor((HDC)w, RGB(255, 255, 255));
        SetBkColor((HDC)w, RGB(33, 24, 27));
        return (LRESULT)editBrush;
    case WM_COMMAND:
        if ((HWND)l == edit && HIWORD(w) == EN_CHANGE && !changing) {
            wchar_t buf[260]{};
            GetWindowTextW(edit, buf, 260);
            if (page.page == Login)
                clientId = buf;
            else {
                query = buf;
                searchDue = GetTickCount64() + (online ? 500 : 100);
            }
            refresh();
        }
        return 0;
    case WM_SYSKEYDOWN:
        if (w == VK_LEFT || w == VK_RIGHT) {
            travel(w == VK_RIGHT);
            return 0;
        }
        break;
    case WM_KEYDOWN:
        key((UINT)w);
        return 0;
    case WM_APPCOMMAND:
        switch (GET_APPCOMMAND_LPARAM(l)) {
        case APPCOMMAND_MEDIA_PLAY_PAUSE:
            toggle();
            return TRUE;
        case APPCOMMAND_MEDIA_NEXTTRACK:
            skip(1);
            return TRUE;
        case APPCOMMAND_MEDIA_PREVIOUSTRACK:
            skip(-1);
            return TRUE;
        }
        break;
    case WM_MOUSEWHEEL:
        if (!onName) {
            float d = GET_WHEEL_DELTA_WPARAM(w) * .77f;
            if (mx < side)
                sideScroll = clamp(sideScroll - d, 0.f, sideEnd);
            else
                scroll = clamp(scroll - d, 0.f, endScroll);
            refresh();
        }
        return 0;
    case WM_MOUSELEAVE:
        motion.point({});
        mx = my = -1;
        lastMove = 0;
        refresh();
        return 0;
    case WM_XBUTTONUP:
        travel(HIWORD(w) == XBUTTON2);
        return TRUE;
    case WM_SETCURSOR:
        if (LOWORD(l) == HTCLIENT) {
            SetCursor(LoadCursorW(nullptr, findHit(mx, my).click ? IDC_HAND : IDC_ARROW));
            return TRUE;
        }
        break;
    case WM_MOUSEMOVE:
    case WM_LBUTTONDOWN:
    case WM_LBUTTONUP:
    case WM_RBUTTONUP: {
        mx = GET_X_LPARAM(l) / dpi;
        my = GET_Y_LPARAM(l) / dpi;
        auto item = findHit(mx, my);
        lastMove = GetTickCount64();
        hoverSent = false;
        if (m == WM_MOUSEMOVE && !dragging)
            motion.point(item.b);
        if (m == WM_MOUSEMOVE) {
            TRACKMOUSEEVENT t{sizeof t, TME_LEAVE, h, 0};
            TrackMouseEvent(&t);
            if (dragging)
                drag(false);
            else if (!motion.enabled)
                refresh();
            else if (!motion.armed)
                motion.play(16);
        }
        if (m == WM_LBUTTONDOWN) {
            logoDown = !onName && logoBox.has(mx, my);
            if (!logoDown)
                logoClicks = {};
            if (!onName)
                SetFocus(h);
            if (item.click && !item.drag)
                motion.press(item.b);
            pressed = true;
            SetCapture(h);
            dragging = item.drag;
            grabOffset = my - bar.y;
            if (dragging)
                drag(false);
        }
        if (m == WM_LBUTTONUP && pressed) {
            bool overLogo = !onName && logoBox.has(mx, my);
            if (logoDown && !overLogo)
                logoClicks = {};
            bool validClick = !overLogo || logoDown;
            int was = dragging;
            if (was)
                drag(true);
            pressed = false;
            dragging = 0;
            ReleaseCapture();
            if (validClick && !was && item.click)
                item.click();
            refresh();
        }
        if (m == WM_RBUTTONUP && item.menu)
            item.menu();
        return 0;
    }
    case WM_CAPTURECHANGED:
        if (pressed && logoDown)
            logoClicks = {};
        logoDown = false;
        pressed = false;
        dragging = 0;
        return 0;
    case WM_TIMER:
        if (w == frameTimer)
            motion.tick();
        else if (w == 1)
            tick();
        return 0;
    case WM_APP + 1: {
        unique_ptr<Task> task((Task *)l);
        (*task)();
        return 0;
    }
    case WM_APP + 5:
        if (w == 1 && !playing() || w == 2 && playing())
            toggle();
        else if (w == 3)
            skip(1);
        else if (w == 4)
            skip(-1);
        return 0;
    case WM_APP + 3:
        refresh();
        return 0;
    case WM_CLOSE:
        closePlayerWindow();
        return 0;
    case WM_QUERYENDSESSION:
        try {
            save();
        } catch (...) {
        }
        return TRUE;
    case WM_ENDSESSION:
        if (w)
            DestroyWindow(h);
        return 0;
    case WM_DESTROY:
        motion.stop();
        KillTimer(h, 1);
        removeTrayIcon();
        updateTransport(h, L"", L"", L"", false);
        stopBrowser();
        stopSolo();
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    try {
        return handle(h, m, w, l);
    } catch (W s) {
        if (m == WM_PAINT) {
            ValidateRect(h, nullptr);
            PostQuitMessage(2);
        } else
            tell(s);
    } catch (...) {
        tell(L"Ошибка Windows");
    }
    return 0;
}
#include "tests.h"
int run(HINSTANCE inst, W args) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    check(RoInitialize(RO_INIT_SINGLETHREADED));
    testing = args == L"--test-logo" || args == L"--soak" || args == L"--test-tray" ||
              args == L"--test-browser" || args == L"--test-solo" || args == L"--test" || args == L"--bench" ||
              args == L"--smoke" || args == L"--snap" || args == L"--check-network";
    if (testing) {
        useSDK = preferPC = false;
        root = fs::current_path() / L"test-output";
    } else {
        PWSTR dest = nullptr;
        check(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &dest));
        root = fs::path(dest) / L"Spotiblood";
        CoTaskMemFree(dest);
    }
    fs::create_directories(root);
    error_code folderError;
    fs::create_directories(soundFolder(), folderError);
    if (!testing) {
        static HANDLE instance = CreateMutexW(nullptr, FALSE, L"Local\\Spotiblood.SingleWindow");
        if (instance && GetLastError() == ERROR_ALREADY_EXISTS) {
            HWND existing = nullptr;
            for (int i = 0; i < 50 && !existing; ++i) {
                existing = FindWindowW(L"Spotiblood.NativePlayer", nullptr);
                if (!existing)
                    Sleep(20);
            }
            if (existing) {
                DWORD pid = 0;
                GetWindowThreadProcessId(existing, &pid);
                if (pid)
                    AllowSetForegroundWindow(pid);
                PostMessageW(existing, showPlayerMessage, 0, 0);
                return 0;
            }
        }
    }
    if (args == L"--test-solo" || args == L"--test" || args == L"--check-network")
        return tests(args);
    check(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, fac.GetAddressOf()));
    check(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                              (IUnknown **)fonts.GetAddressOf()));
    check(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic)));
    WNDCLASSW wc{};
    wc.hInstance = inst;
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpfnWndProc = proc;
    wc.lpszClassName = testing ? L"Spotiblood.TestPlayer" : L"Spotiblood.NativePlayer";
    RegisterClassW(&wc);
    RECT area{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &area, 0);
    float scale = GetDpiForSystem() / 96.f;
    int width = min(int(1260 * scale), int(area.right - area.left - 40)),
        height = min(int(782 * scale), int(area.bottom - area.top - 30));
    HWND h =
        CreateWindowExW(WS_EX_APPWINDOW, wc.lpszClassName, L"Spotiblood", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                        (area.right + area.left - width) / 2, (area.bottom + area.top - height) / 2, width,
                        height, nullptr, nullptr, inst, nullptr);
    if (!h)
        throw W(L"Не удалось создать окно");
    BOOL dark = TRUE;
    DwmSetWindowAttribute(h, 20, &dark, sizeof dark);
    if (args == L"--snap") {
        snapshots();
        return 0;
    }
    if (args == L"--test-browser" || args == L"--soak")
        return testBrowser(args == L"--soak");
    ShowWindow(h, testing ? SW_SHOWNOACTIVATE : SW_SHOWNORMAL);
    if (!IsWindowVisible(h))
        ShowWindow(h, SW_SHOWNOACTIVATE);
    UpdateWindow(h);
    if (args == L"--test-logo")
        return testLogo();
    if (args == L"--test-tray")
        return testTrayExit();
    if (args == L"--bench")
        return benchmark();
    if (args == L"--smoke")
        return smoke();
    restore();
    discoverSolo();
    if (fs::exists(root / L"session.bin"))
        web.push([] {
            try {
                spotify.restore();
                spotify.exchange("grant_type=refresh_token&refresh_token=" + encode(spotify.renew));
                post([allowed = spotify.canStream] {
                    streamPermission = allowed;
                    connected();
                });
            } catch (...) {
                post([] { tell(L"Нажми «Войти», чтобы обновить доступ Spotify."); });
            }
        });
    refresh();
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (msg.message == WM_KEYDOWN && msg.hwnd == h && msg.wParam == VK_OEM_2) {
            key(VK_OEM_2);
            continue;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return (int)msg.wParam;
}
int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR args, int) {
    int result = 1;
    try {
        result = run(inst, args);
    } catch (...) {
        W s = L"Не удалось запустить Spotiblood";
        try {
            throw;
        } catch (W err) {
            s = err;
        } catch (...) {
        }
        if (testing)
            ofstream(root / L"error.txt") << utf(s);
        else
            MessageBoxW(nullptr, s.c_str(), L"Spotiblood", MB_ICONERROR);
    }
    ExitProcess(result);
}
