#pragma once
void snapshot(W name, Page p, int w = 1260, int h = 782, float scale = 1) {
    page = {p};
    if (p == Search)
        page.query = query;
    Wd = (float)w;
    Ht = (float)h;
    dpi = scale;
    loadView();
    if (p == Liked) {
        loading = false;
        for (int i = 0; i < 32; i++) {
            rows.push_back({L"spotify:track:demo" + to_wstring(i), L"Тестовая запись " + to_wstring(i + 1),
                            L"Демо", L"Spotify", L"", 180400});
            likedCloud.insert(rows.back().id);
        }
        current = rows[1];
    }
    if (p == Search) {
        profile = L"Демо";
        loading = false;
        rows = {{L"spotify:track:demo1", L"Музыка ночи", L"Демо", L"Запись 01", L"", 182000},
                {L"spotify:track:demo2", L"Музыка города", L"Тестовый артист", L"Запись 02", L"", 201000}};
    }
    dropImages();
    ComPtr<IWICBitmap> img;
    check(wic->CreateBitmap(int(w * scale), int(h * scale), GUID_WICPixelFormat32bppPBGRA, WICBitmapCacheOnLoad,
                            &img));
    ComPtr<ID2D1RenderTarget> target;
    check(fac->CreateWicBitmapRenderTarget(
        img.Get(),
        RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE, PixelFormat(), 96 * scale, 96 * scale),
        &target));
    rt = target.Get();
    draw();
    rt = nullptr;
    dropImages();
    // Match the native window shape in exported previews.
    target.Reset();
    {
        int width = int(w * scale), height = int(h * scale), d = int(40 * scale + .5f);
        HRGN outline = CreateRoundRectRgn(0, 0, width + 1, height + 1, d, d);
        ComPtr<IWICBitmapLock> bits;
        check(img->Lock(nullptr, WICBitmapLockWrite, &bits));
        UINT stride = 0, count = 0;
        BYTE *pixels = nullptr;
        check(bits->GetStride(&stride));
        check(bits->GetDataPointer(&count, &pixels));
        for (int j = 0; j < d / 2; j++)
            for (int i = 0; i < d / 2; i++)
                for (int y : {j, height - 1 - j})
                    for (int x : {i, width - 1 - i})
                        if (!PtInRegion(outline, x, y))
                            memset(pixels + y * stride + x * 4, 0, 4);
        DeleteObject(outline);
    }
    ComPtr<IWICStream> stream;
    check(wic->CreateStream(&stream));
    check(stream->InitializeFromFilename((root / (name + L".png")).c_str(), GENERIC_WRITE));
    ComPtr<IWICBitmapEncoder> png;
    check(wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, &png));
    check(png->Initialize(stream.Get(), WICBitmapEncoderNoCache));
    ComPtr<IWICBitmapFrameEncode> frame;
    check(png->CreateNewFrame(&frame, nullptr));
    check(frame->Initialize(nullptr));
    check(frame->WriteSource(img.Get(), nullptr));
    check(frame->Commit());
    check(png->Commit());
}
void snapshots() {
    snapshot(L"home", Home);
    snapshot(L"compact", Home, 924, 645);
    soloPath = L"soloist.exe";
    preferPC = true;
    snapshot(L"settings", Settings);
    snapshot(L"small-settings", Settings, 924, 645);
    soloPath.clear();
    preferPC = false;
    snapshot(L"login", Login, 960, 680);
    clientId = W(32, L'0');
    useSDK = true;
    waiting = true;
    snapshot(L"signin", Login, 960, 680);
    clientId.clear();
    useSDK = waiting = false;
    online = true;
    profile = L"Демо";
    spotify.fixture = [](S, W, J) { return J::object(); };
    snapshot(L"liked", Liked, 1344, 756);
    query = L"Музыка";
    snapshot(L"search", Search, 1100, 710);
    online = false;
}
double sinceStart() {
    FILETIME born{}, b{}, c{}, d{}, now{};
    GetProcessTimes(GetCurrentProcess(), &born, &b, &c, &d);
    GetSystemTimePreciseAsFileTime(&now);
    auto val = [](FILETIME t) { return (ULONGLONG(t.dwHighDateTime) << 32) | t.dwLowDateTime; };
    return (val(now) - val(born)) / 10000.;
}
int benchmark() {
    double ms = sinceStart();
    if (!screen || !ink || hits.empty())
        throw W(L"Нет отрисованного кадра");
    PROCESS_MEMORY_COUNTERS_EX stats{};
    stats.cb = sizeof stats;
    GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS *)&stats, sizeof stats);
    ofstream(root / L"bench.csv", ios::app)
        << ms << "," << stats.WorkingSetSize / 1048576. << "," << stats.PrivateUsage / 1048576. << "," << Wd
        << "," << Ht << "," << dpi << "\n";
    return 0;
}
int tests(W args) {
    ofstream out(root / (args == L"--test"        ? L"tests.txt"
                         : args == L"--test-solo" ? L"solo-tests.txt"
                                                  : L"net-tests.txt"));
    int failures = 0;
    auto test = [&](bool ok, S what) {
        out << (ok ? "PASS " : "FAIL ") << what << endl;
        if (!ok)
            ++failures;
    };
    if (args == L"--check-network") {
        auto a = request(L"api.spotify.com", L"/v1/me");
        ofstream(root / L"network.txt") << a.status;
        return a.status == 401 ? 0 : 1;
    }
    if (args == L"--test-solo") {
        SoloSocket ws;
        test(ws.logged && !ws.active, "read local Soloist status");
        auto state = ws.snapshot();
        test(num(get(state, "position"), "position_ms") == 4300 && str(state, "status") == "paused",
             "read Soloist playback snapshot before command response");
        ws.sendCommand("activate");
        singlePlay(ws, J{{"uris", J::array({"spotify:track:test"})}});
        soloControl(ws, "pause");
        soloControl(ws, "seek?position_ms=45000");
        soloControl(ws, "volume?volume_percent=47");
        soloControl(ws, "repeat?state=context");
        return failures;
    }
    PWSTR localDir = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &localDir))) {
        fs::path candidate = fs::path(localDir) / L"Spotiblood" / L"Soloist" / L"soloist.exe";
        CoTaskMemFree(localDir);
        std::error_code ec;
        if (fs::is_regular_file(candidate, ec))
            test(signedSoloist(candidate.wstring()), "Windows trust and Spotify AB publisher");
    }
    test(
        pcDevice(J::parse(
            R"({"devices":[{"name":"Phone","id":"phone","is_active":true},{"name":"Spotiblood PC","id":"pc","is_active":false}]})")) ==
            L"pc",
        "PC beats active phone");
    test(pcDevice(J::parse(R"({"devices":[{"name":"Phone","id":"phone"}]})")).empty(),
         "do not fall back to phone");
    test(pcDevice(J::parse(R"({"devices":[{"name":"Spotiblood","id":"browser","is_active":true}]})")).empty(),
         "never mistake the former browser for the native device");
    test(firstUri(J::parse(R"({"offset":{"uri":"spotify:track:selected"}})")) == "spotify:track:selected",
         "playlist fallback plays selected row");
    test(playbackPath("play", L"pc") == "me/player/play?device_id=pc", "explicit local device target");
    test(decodeReply({200, S(27, 'x')}, "me/player/pause?device_id=pc", L"PUT").is_null() &&
             decodeReply({200, "Accepted"}, "me/player/next", L"POST").is_null() &&
             decodeReply({204, {}}, "me/player/play", L"PUT").is_null(),
         "successful player writes require no JSON");
    bool invalid = false;
    try {
        decodeReply({200, "broken"}, "me/player", L"GET");
    } catch (W) {
        invalid = true;
    }
    test(invalid, "malformed GET still rejected");
    J resume = resumeBody(J::parse(R"({"uris":["spotify:track:a","spotify:track:b","spotify:track:c"]})"),
                          L"spotify:track:b", 41789);
    test(resume["position_ms"] == 41789 && resume["uris"].size() == 2 && resume["uris"][0] == "spotify:track:b",
         "restart preserves position and remaining queue");
    bool genreLookup = false;
    spotify.fixture = [&](S path, W verb, J) -> J {
        if (verb != L"GET" || !path.starts_with("search?"))
            throw W(L"Unexpected mix request");
        if (path.find("genre%3A") != S::npos) {
            genreLookup = true;
            return J::parse(
                R"({"tracks":{"items":[{"uri":"spotify:track:genre","name":"Related","artists":[{"name":"Nova"}]},{"uri":"spotify:track:blocked","name":"Unused","is_playable":false,"artists":[{"name":"Other"}]}]}})");
        }
        if (path.find("artist%3A%22Guest") != S::npos)
            return J::parse(
                R"({"tracks":{"items":[{"uri":"spotify:track:guest","name":"Guest solo","artists":[{"name":"Guest"}]}]}})");
        return J::parse(
            R"({"artists":{"items":[{"name":"Artist","genres":["synthwave"]}]},"tracks":{"items":[{"uri":"spotify:track:original","name":"Fire","artists":[{"name":"Artist"}]},{"uri":"spotify:track:remaster","name":"Fire - Remaster","artists":[{"name":"Artist"}]},{"uri":"spotify:track:another","name":"Home","artists":[{"name":"Artist"},{"name":"Guest"}]},{"uri":"spotify:track:wrong","name":"Firework","artists":[{"name":"Unrelated"}]}]}})");
    };
    Item seed{L"spotify:track:original", L"Fire", L"Artist"};
    auto matched = gatherMix(seed, L"", mixTicket);
    auto songs = matched.mix(12);
    test(genreLookup && matched.genre == L"synthwave" && songs.size() == 4 && songs[0].id == seed.id &&
             songs[1].by != L"Artist",
         "smart mix keeps seed and finds genre and collaborator tracks");
    test(none_of(songs.begin(), songs.end(),
                 [](const Item &t) {
                     return t.name == L"Firework" || t.name == L"Unused" || t.id.ends_with(L":remaster");
                 }),
         "no title matches, blocked songs or remaster duplicates");
    spotify.fixture = {};
    test(challenge("dBjftJeZ4CVP-mB92K27uhbUJU1p1r_wW1gFWFOEjXk") ==
             "E9Melhoa2OwvFrEMTJguCHaoeK1t8URWbuGJSstw-cM",
         "PKCE RFC 7636");
    test(nonce().size() == 64 && nonce() != nonce(), "random verifier");
    test(parameter("/callback?code=a%2Bb&state=123", "code") == "a+b", "loopback parsing");
    try {
        test(protect(protect("test only", true), false) == "test only", "DPAPI");
    } catch (...) {
        out << "SKIP DPAPI unavailable in this logon session, memory-only mode" << endl;
    }
    test(
        !Item{L"file.mp3"}.song() &&
            parseList(
                J::parse(R"([{"uri":"spotify:local:artist:1"},{"uri":"spotify:track:local","is_local":true}])"))
                .empty(),
        "ignore local files and Spotify local records");
    J fixture = J::parse(
        R"([{"item":{"uri":"spotify:track:1","name":"A","artists":[{"name":"X"}],"album":{"name":"B","images":[{"url":"C"}]},"duration_ms":12}},{"track":{"uri":"spotify:track:2","name":"D"}},{"item":null}])");
    auto items = parseList(fixture);
    test(items.size() == 2 && items.at(0).pic == L"C" && items[0].by == L"X" && items[1].name == L"D",
         "playlist response including legacy and unavailable rows");
    test(spotifyResource(L"https://open.spotify.com/intl-ru/album/0123456789012345678901?si=abc") ==
                 "albums/0123456789012345678901" &&
             spotifyResource(L"spotify:track:0123456789012345678901") == "tracks/0123456789012345678901",
         "Spotify links");
    return failures;
}

int testBrowser(bool soak = false) {
    ofstream out(root / (soak ? L"soak.txt" : L"browser.txt"));
    launchBrowser(0, true, false, soak);
    out << "Isolated browser launched" << endl;
    bool popped = false;
    auto end = GetTickCount64() + (soak ? 335000 : 25000);
    while (!sdkDiagnostic && GetTickCount64() < end) {
        MSG m;
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
        if (!engine)
            break;
        if (auto h = sdkWindow(engine); h && IsWindowVisible(h))
            popped = true;
        Sleep(18);
    }
    out << "SDK, EME and audio clock " << sdkDiagnostic << endl;
    if (soak) {
        auto count = engine ? engine->syncCount.load() : 0;
        out << "Sync count " << count << endl;
        if (count < 700)
            sdkDiagnostic = -1;
    }
    out << "Visible window " << popped << endl;
    out << "Status " << utf(note) << endl;
    stopBrowser();
    DestroyWindow(wnd);
    return sdkDiagnostic == 1 && !popped ? 0 : 1;
}
int testTrayExit() {
    closeToTray = true;
    SendMessageW(wnd, WM_CLOSE, 0, 0);
    if (!inTray || IsWindowVisible(wnd))
        return 1;
    trayAction(TrayExit);
    return !IsWindow(wnd) && !inTray ? 0 : 1;
}
void testTap(int x, int y) {
    auto point = MAKELPARAM(int(x * dpi), int(y * dpi));
    SendMessageW(wnd, WM_LBUTTONDOWN, MK_LBUTTON, point);
    SendMessageW(wnd, WM_LBUTTONUP, 0, point);
}
int testLogo() {
    ofstream log(root / L"logo.txt");
    auto checkStep = [&](bool ok, S name) {
        log << (ok ? "PASS " : "FAIL ") << name << endl;
        return ok;
    };
    go({Settings});
    UpdateWindow(wnd);
    for (int n = 0; n < 9; ++n)
        testTap(33, 29);
    if (!checkStep(!logoBusy && logoClicks.clicks == 9 && page.page == Home && history.size() == 2,
                   "nine logo clicks stay silent, single home navigation"))
        return 1;
    testTap(89, 30);
    if (!checkStep(!logoBusy && logoClicks.clicks == 0, "wordmark interrupts sequence"))
        return 1;
    auto old = current.id;
    auto overrideFile = customLogoSound();
    log << "Source " << (overrideFile.empty() ? "built-in MP3" : utf(overrideFile.filename().wstring()))
        << endl;
    for (int n = 0; n < 10; ++n)
        testTap(33, 29);
    if (!checkStep(logoBusy && logoClicks.clicks == 0, "tenth logo click starts one audio worker"))
        return 1;
    auto deadline = GetTickCount64() + 10000;
    while (logoBusy && GetTickCount64() < deadline) {
        MSG m;
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
        Sleep(5);
    }
    log << "PCM frames " << logoFrames << endl;
    if (!checkStep(!logoBusy && logoFrames > 0 && old == current.id && !engine && !remote,
                   "decoded logo audio and completed muted output without Spotify"))
        return 1;
    return 0;
}
int smoke() {
    ofstream out(root / L"smoke.txt");
    int failures = 0;
    auto test = [&](bool ok, S what) {
        out << (ok ? "PASS " : "FAIL ") << what << endl;
        if (!ok)
            ++failures;
    };
    auto wait = [](int ms, function<bool()> predicate) {
        ULONGLONG end = GetTickCount64() + ms;
        while (GetTickCount64() < end) {
            MSG msg;
            while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
            if (predicate())
                return true;
            Sleep(8);
        }
        return false;
    };
    test(IsWindowVisible(wnd) && rt && hits.size() > 12, "window and first frame");
    LogoClicks taps;
    int fired = 0;
    for (int n = 0; n < 20; n++)
        if (taps.tap(n * 150))
            fired += n == 9 || n == 19 ? 1 : 100;
    test(fired == 2 && taps.clicks == 0, "ten taps trigger once per group");
    for (int n = 0; n < 9; ++n)
        taps.tap(4000 + n * 100);
    test(!taps.tap(5301) && taps.clicks == 1, "half second pause breaks logo sequence");
    taps = {};
    for (int n = 0; n < 9; ++n)
        taps.tap(1000 + n * 370);
    test(!taps.tap(4330) && taps.clicks == 1, "logo series limited to three seconds");
    test(!(GetWindowLongPtrW(wnd, GWL_EXSTYLE) & WS_EX_ACCEPTFILES), "no file drop target");
    HRGN outline = CreateRectRgn(0, 0, 0, 0);
    test(GetWindowRgn(wnd, outline) != ERROR && !PtInRegion(outline, 0, 0) && PtInRegion(outline, 40, 40),
         "native rounded window region");
    DeleteObject(outline);
    RECT client{};
    GetClientRect(wnd, &client);
    roundWindow(wnd, client.right, client.bottom, true);
    HRGN full = CreateRectRgn(0, 0, 0, 0);
    test(GetWindowRgn(wnd, full) == ERROR || PtInRegion(full, 0, 0), "maximized window fills work area");
    roundWindow(wnd, client.right, client.bottom, false);
    test(GetWindowRgn(wnd, full) != ERROR && !PtInRegion(full, 0, 0), "restore reapplies rounded corners");
    DeleteObject(full);
    motion.enabled = true;
    createList();
    test(motion.armed, "navigation starts animation timer");
    test(page.page == Login && !onName, "creating a Spotify playlist requires sign-in");
    writeFile(root / L"settings.json", R"({"sdk":true,"pc":false,"auto":false})");
    restore();
    loginClick();
    test(preferPC && !useSDK && !engine, "old default migrates to Soloist and login keeps native output");
    soloState = SoloState::Starting;
    soloProcess = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    auto pendingTrack = J{{"uris", J::array({"spotify:track:pending"})}};
    command("play", L"PUT", pendingTrack);
    test(hasDelayedPlay && delayedPlay == pendingTrack && !engine && page.page == Login,
         "cold start preserves the queue and does not launch a browser or open settings");
    toggle();
    test(!hasDelayedPlay && !running, "second play click cancels the pending native track");
    stopSolo();
    writeFile(root / L"settings.json", R"({"sdk":false,"pc":false})");
    restore();
    test(!preferPC && !useSDK, "existing external Connect output is preserved");
    useBrowser();
    useSDK = false;
    restore();
    test(useSDK && !preferPC, "explicit browser choice is remembered");
    selectOutput(false);
    go({Home});
    SendMessageW(wnd, WM_CLOSE, 0, 0);
    test(!motion.armed, "hide stops animation timer");
    test(!rt && !screen && cache.empty(), "tray releases render surface and album art");
    test(inTray && IsWindow(wnd) && !IsWindowVisible(wnd), "close to Windows tray");
    if (inTray) {
        SendMessageW(wnd, taskbarCreated, 0, 0);
        test(inTray && !IsWindowVisible(wnd), "tray icon survives Explorer restart notification");
        SendMessageW(wnd, trayCallback, trayV4 ? 0 : trayId,
                     trayV4 ? MAKELPARAM(NIN_SELECT, trayId) : WM_LBUTTONUP);
    }
    test(IsWindowVisible(wnd) && !inTray, "tray click restores player");
    go({Settings});
    UpdateWindow(wnd);
    auto toggleTray =
        find_if(hits.begin(), hits.end(), [](const Hit &item) { return item.help == L"Работа в фоне"; });
    test(closeToTray && toggleTray != hits.end(), "background playback enabled by default");
    if (toggleTray != hits.end()) {
        auto click = toggleTray->click;
        click();
        closeToTray = true;
        restore();
        test(!closeToTray, "background setting stays off across restart");
        click();
    }
    go({Home});
    UpdateWindow(wnd);
    auto z = findHit(L + 55, top + 355);
    test((bool)z.click, "shelf action");
    test(IsWindowVisible(wnd), "visible");
    test(wait(1000, [] { return !motion.armed; }), "animation timer stops at idle");
    auto memory = []() {
        PROCESS_MEMORY_COUNTERS_EX s{};
        GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS *)&s, sizeof s);
        return s.WorkingSetSize / 1048576.;
    };
    auto startMiB = memory(), peak = startMiB;
    bool allSettled = true;
    for (int i = 0; i < 10; i++) {
        mx = L + C * ((i % 5) + .5f) / 5;
        my = top + 350;
        auto tile = findHit(mx, my);
        motion.point(tile.b);
        motion.press(tile.b);
        refresh();
        allSettled &= wait(850, [&] {
            peak = max(peak, memory());
            return !motion.armed;
        });
    }
    test(allSettled, "ten consecutive pointer animations settle");
    out << "Working set MiB before, peak and after 10 hover/press animations " << startMiB << " " << peak << " "
        << memory() << endl;
    motion.enabled = false;
    motion.pageChange();
    test(!motion.armed && motion.entry() == 0, "reduced motion disables tweening");
    motion.preference();
    mx = my = -1;
    save();
    auto stored = loadJson(root / L"settings.json");
    test(!stored.contains("lists") && !stored.contains("eq") && !stored.contains("likes") &&
             stored.contains("sdk"),
         "only Spotify preferences saved");
    PROCESS_MEMORY_COUNTERS_EX stats{};
    GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS *)&stats, sizeof stats);
    out << "Working set after navigation MiB " << stats.WorkingSetSize / 1048576. << endl;
    useSDK = false; // The first fixture emulates Spotify Connect before enabling the SDK.
    // Exercise the same request dispatcher and UI handlers without a real account.
    atomic<bool> played = false, sdkPlayed = false, mixSent = false;
    Item demo{L"spotify:track:demo", L"Ocean", L"Pulse"};
    spotify.fixture = [&](S path, W verb, J data) -> J {
        if (path.starts_with("search?") && path.find("Pulse") != S::npos)
            return J::parse(
                R"({"tracks":{"items":[{"uri":"spotify:track:mix","name":"City","artists":[{"name":"Pulse"}]}]}})");
        if (path == "me/player/play?device_id=test" && firstUri(data) == "spotify:track:demo") {
            mixSent = data.at("uris") == J::array({"spotify:track:demo", "spotify:track:mix"});
            return {};
        }
        if (path.starts_with("search?"))
            return J::parse(
                R"({"tracks":{"items":[{"uri":"spotify:track:1","name":"Example","duration_ms":3000}]}})");
        if (path.starts_with("me/player?additional_types="))
            return J::parse(
                R"({"device":{"name":"Phone","id":"phone"},"is_playing":true,"item":{"uri":"spotify:track:2"}})");
        if (path == "me/player/devices")
            return J::parse(
                R"({"devices":[{"name":"Spotiblood PC","id":"test","type":"Computer","is_active":true}]})");
        if (path == "me/player/play?device_id=sdk-device" && verb == L"PUT" &&
            data.at("uris").at(0) == "spotify:track:1") {
            sdkPlayed = true;
            return {};
        }
        if (path == "me/player/play?device_id=test" && verb == L"PUT" &&
            data.at("uris").at(0) == "spotify:track:1") {
            played = true;
            return {};
        }
        throw W(L"Unexpected offline test request");
    };
    online = true;
    go({Devices});
    test(wait(3000, [] { return !loading; }) && devices.size() == 1, "Spotify Connect device list (fixture)");
    chosen = L"test";
    go({Search, {}, L"Example"});
    test(wait(3000, [] { return !loading; }) && rows.size() == 1 && rows[0].cloud(),
         "Spotify search (fixture)");
    playRows(rows, 0);
    test(wait(3000, [&] { return played.load(); }) && remote && current.cloud(),
         "Spotify play request (fixture)");
    auto oldRows = rows;
    rows = {demo, {L"spotify:track:incorrect", L"Ocean", L"Somebody Else"}};
    smartMix = true;
    playRows(rows, 0);
    test(wait(3000, [&] { return mixSent.load(); }),
         "search starts an artist-based Spotify queue rather than namesakes");
    rows = move(oldRows);
    selectOutput(true);
    soloState = SoloState::Ready;
    chosen = L"test";
    poll();
    test(wait(3000, [] { return !fetching; }) && chosen == L"test" && current.id.empty(),
         "phone state cannot steal PC playback");
    save();
    preferPC = false;
    restore();
    test(preferPC, "restore PC preference");
    remote = true;
    current = demo;
    auto snapshot = J::parse(
        R"({"is_active":true,"item":{"uri":"spotify:track:demo"},"status":"playing","position":{"position_ms":4500}})");
    soloClock(snapshot);
    test(running && positionMs == 4500 && !engine, "Soloist drives progress without browser");
    snapshot["status"] = "buffering";
    soloClock(snapshot);
    test(!running, "buffering suspends local progress");
    snapshot["status"] = "playing";
    snapshot["is_active"] = false;
    soloClock(snapshot);
    test(!running, "inactive native player stays stopped");
    selectOutput(false);
    useSDK = streamPermission = true;
    engine = make_shared<SDKSession>();
    playRows(rows, 0);
    test(sdkWaiting && !running && !sdkPlayed, "Web playback waits for SDK readiness");
    sdkEvent("ready/invalid/");
    test(sdkWaiting && sdkDevice.empty(), "invalid SDK device ignored");
    sdkEvent("ready/sdk-device");
    test(wait(3000, [&] { return sdkPlayed.load(); }) && !sdkWaiting && !running && chosen == L"sdk-device",
         "selected song routed to Web Playback device");
    sdkEvent("state/1/2/0/3000");
    sdkEvent("state/1/1/0/3000");
    sdkEvent("state/1/1/0/3000");
    test(!running && positionMs == 0, "loading or stalled SDK leaves the clock stopped");
    sdkTick(GetTickCount64() + 9000);
    test(sdkGesture && sdkHidden && engine->sync().at("commands").empty(),
         "slow startup only offers manual window");
    sdkEvent("state/1/1/800/3000");
    test(!sdkGesture && sdkHidden, "successful background audio clears manual prompt");
    test(running && positionMs == 800, "SDK progress starts playback");
    SendMessageW(wnd, WM_CLOSE, 0, 0);
    sdkEvent("state/1/1/1190/3000");
    test(inTray && engine && running && positionMs == 1190, "SDK remains live while hidden");
    SendMessageW(wnd, showPlayerMessage, 0, 0);
    test(!inTray && IsWindowVisible(wnd), "second launch restores from tray");
    if (!engine || sdkDevice.empty())
        return failures + 1;
    toggle();
    test(!running && engine->sync().at("commands").back() == "pause", "pause via SDK");
    sdkEvent("state/1/0/1400/3000");
    test(!running && positionMs == 1400, "Web Playback paused position");
    poll();
    test(wait(3000, [] { return !fetching; }) && chosen == L"sdk-device" && current.id == L"spotify:track:1",
         "ignore phone while browser is selected");
    if (!engine || sdkDevice.empty())
        return failures + 1;
    toggle();
    test(!running && engine->sync().at("commands").back() == "resume", "resume waits for SDK progress");
    sdkEvent("state/1/1/1450/3000");
    sdkEvent("state/1/1/1900/3000");
    sdkTick(GetTickCount64() + 5000);
    test(!running && positionMs == 1900, "stale clock stops when SDK is silent");
    sdkEvent("offline");
    sdkTick(GetTickCount64() + 2000);
    test(engine && sdkOfflineSince, "short disconnect keeps the audio engine");
    sdkEvent("ready/sdk-device");
    test(!sdkOfflineSince, "reconnection cancels recovery timer");
    lengthMs = 180000;
    positionMs = 45300;
    skip(-1);
    test(positionMs == 0 && engine->sync().at("commands") == J::array({"seek?position_ms=0"}),
         "previous restarts current track");
    positionMs = 45310; // stale position while the SDK processes the seek
    trayAction(TrayPrevious);
    test(engine->sync().at("commands") == J::array({"previous"}),
         "second previous works before SDK confirms rewind");
    positionMs = 2999;
    key(VK_MEDIA_PREV_TRACK);
    test(engine->sync().at("commands") == J::array({"previous"}), "previous during first three seconds");
    positionMs = 3000;
    SendMessageW(wnd, WM_APP + 5, 4, 0);
    test(positionMs == 0 && engine->sync().at("commands") == J::array({"seek?position_ms=0"}),
         "SMTC previous at three seconds");
    positionMs = 1900;
    skip(1);
    test(engine->sync().at("commands").back() == "next", "skip via SDK");
    recoverSDK(GetTickCount64());
    test(sdkWaiting && sdkPending["position_ms"] == 1900 && firstUri(sdkPending) == "spotify:track:1",
         "unexpected exit schedules exact resume");
    shutdownSDK();
    engine = make_shared<SDKSession>();
    sdkPaused = true;
    recoverSDK(GetTickCount64());
    test(!sdkWaiting && !engine, "never auto-start a paused track");
    closeToTray = false;
    SendMessageW(wnd, WM_CLOSE, 0, 0);
    test(!IsWindow(wnd) && !inTray, "disabled tray setting exits on close");
    return failures;
}
