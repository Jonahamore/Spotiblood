#pragma once
void snapshot(W name, Page p, int w = 1260, int h = 782, float scale = 1) {
    page = {p};
    Wd = (float)w;
    Ht = (float)h;
    dpi = scale;
    loadView();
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
    snapshot(L"eq", Equalizer, 1050, 680, 1.25f);
    snapshot(L"login", Login, 960, 680);
    clientId = W(32, L'0');
    useSDK = true;
    waiting = true;
    snapshot(L"signin", Login, 960, 680);
    clientId.clear();
    useSDK = waiting = false;
    for (int i = 0; i < 10000; i++)
        files.push_back({L"file" + to_wstring(i), L"Тестовая запись " + to_wstring(i + 1), L"Проверка аудио",
                         L"Папка", L"", 180400});
    current = files[1];
    likes = {files[2]};
    snapshot(L"list", Files);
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
            R"({"devices":[{"name":"Phone","id":"phone","is_active":true},{"name":"Spotiblood","id":"pc","is_active":false}]})")) ==
            L"pc",
        "PC beats active phone");
    test(pcDevice(J::parse(R"({"devices":[{"name":"Phone","id":"phone"}]})")).empty(),
         "do not fall back to phone");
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
    auto tags = readLrc("[00:01.25][00:05.8]test");
    test(tags.size() == 2 && tags.front().first == 1250 && tags.back().first == 5800, "local LRC timestamps");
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
    Item a{L"1", L"Начало"}, b{L"2"}, c{L"3"};
    Line q;
    q.start({a, b, c}, 0);
    q.mine.push_back({c});
    test(q.next(true) && q.now.t.id == c.id && q.next(true) && q.now.t.id == b.id, "priority queue");
    q.repeat = 2;
    test(q.next(false) && q.now.t.id == b.id, "repeat one");
    q.repeat = 1;
    q.next(true);
    test(q.next(true) && q.now.t.id == a.id, "repeat all");
    q.shuffled = true;
    q.deal();
    test(q.rest.size() == 2, "shuffle");
    test(J(a).get<Item>().name == a.name, "unicode storage");
    J fixture = J::parse(
        R"([{"item":{"uri":"spotify:track:1","name":"A","artists":[{"name":"X"}],"album":{"name":"B","images":[{"url":"C"}]},"duration_ms":12}},{"track":{"uri":"spotify:track:2","name":"D"}},{"item":null}])");
    auto items = parseList(fixture);
    test(items.size() == 2 && items.at(0).pic == L"C" && items[0].by == L"X" && items[1].name == L"D",
         "playlist response including legacy and unavailable rows");
    test(spotifyResource(L"https://open.spotify.com/intl-ru/album/0123456789012345678901?si=abc") ==
                 "albums/0123456789012345678901" &&
             spotifyResource(L"spotify:track:0123456789012345678901") == "tracks/0123456789012345678901",
         "Spotify links");
    volume = 100;
    short data[4096]{};
    data[0] = 16000;
    Eq eq;
    eq.run(data, 2048);
    test(abs(data[0] - 16000) < 2, "flat EQ");
    setPreset(1);
    data[0] = 30000;
    eq.run(data, 2048);
    test(data[2] != 0 && isfinite(eq.gain), "EQ impulse response");
    // Silent 48 kHz mono input exercises resampling without playing music.
    auto path = root / L"silence.wav";
    {
        ofstream f(path, ios::binary);
        auto put = [&](int x, int n = 4) { f.write((char *)&x, n); };
        f << "RIFF";
        put(96036);
        f << "WAVEfmt ";
        put(16);
        put(1, 2);
        put(1, 2);
        put(48000);
        put(96000);
        put(2, 2);
        put(16, 2);
        f << "data";
        put(96000);
        f << S(96000, '\0');
    }
    try {
        auto rd = decoder(path.wstring());
        int n = 0;
        while (true) {
            ComPtr<IMFSample> s;
            DWORD f = 0;
            check(rd->ReadSample(MF_SOURCE_READER_FIRST_AUDIO_STREAM, 0, nullptr, &f, nullptr, &s));
            if (s) {
                DWORD size;
                s->GetTotalLength(&size);
                n += size / 4;
            }
            if (f & MF_SOURCE_READERF_ENDOFSTREAM)
                break;
        }
        test(abs(n - 44100) < 200, "Media Foundation 48k mono -> stereo 44.1k, frames " + to_string(n));
    } catch (W e) {
        test(false, "decoder " + utf(e));
    }
    for (auto ext : {L"mp3", L"flac", L"m4a", L"wma", L"aac", L"ogg", L"opus", L"aiff"}) {
        auto p = root / (W(L"silence.") + ext);
        if (!fs::exists(p))
            continue;
        try {
            auto rd = decoder(p.wstring());
            DWORD flags = 0;
            ComPtr<IMFSample> sample;
            check(rd->ReadSample(MF_SOURCE_READER_FIRST_AUDIO_STREAM, 0, nullptr, &flags, nullptr, &sample));
            out << "FORMAT " << utf(ext) << (sample ? " OK" : " no frame") << endl;
        } catch (W s) {
            out << "FORMAT " << utf(ext) << " unsupported " << utf(s) << endl;
        }
    }
    try {
        Device dev;
        dev.open();
        short zeros[2048]{};
        dev.send(zeros, 1024, eq);
        for (int i = 0; i < 100 && dev.busy(dev.slots[0]); i++)
            WaitForSingleObject(dev.signal, 20);
        test(!dev.busy(dev.slots[0]), "Windows sound output silent buffer");
    } catch (W e) {
        test(false, utf(e));
    }
    return failures;
}

int testBrowser() {
    ofstream out(root / L"browser.txt");
    launchBrowser(0, true);
    out << "Isolated browser launched" << endl;
    bool popped = false;
    auto end = GetTickCount64() + 25000;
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
    auto file = (root / L"silence.wav").wstring();
    importPaths({file, file});
    test(wait(6000, [] { return !scanning; }) && page.page == Files && rows.size() == 1,
         "import, metadata, deduplication");
    if (files.empty())
        return 2;
    setupInput(L"", true);
    SetWindowTextW(edit, L"silence");
    doSearch();
    test(page.page == Search && rows.size() == 1, "search");
    like(files[0]);
    go({Liked});
    test(rows.size() == 1, "like and navigation");
    go({Albums});
    test(rows.size() == 1, "local albums");
    playRows(rows, 0);
    test(page.page == Group && rows.size() == 1, "local album tracks");
    createList(false, files[0]);
    SetWindowTextW(nameEdit, L"Тест");
    finishPrompt(true);
    test(page.page == LocalList && rows.size() == 1, "new local playlist");
    volume = 0;
    playRows(rows, 0);
    test(wait(4000, [] { return positionMs >= 100; }) && playing(), "audio thread + playhead");
    test(lengthMs >= 980 && lengthMs <= 1020, "duration");
    int startAt = positionMs.load();
    SendMessageW(wnd, WM_CLOSE, 0, 0);
    test(inTray && IsWindow(wnd) && !IsWindowVisible(wnd), "close to Windows tray");
    test(wait(450, [&] { return positionMs.load() >= startAt + 90; }) && playing(),
         "playback advances while hidden");
    if (inTray) {
        SendMessageW(wnd, taskbarCreated, 0, 0);
        test(inTray && !IsWindowVisible(wnd), "tray icon survives Explorer restart notification");
        SendMessageW(wnd, trayCallback, trayV4 ? 0 : trayId,
                     trayV4 ? MAKELPARAM(NIN_SELECT, trayId) : WM_LBUTTONUP);
    }
    test(IsWindowVisible(wnd) && !inTray, "tray click restores player");
    toggle();
    test(paused, "pause");
    seekTo(420);
    test(positionMs == 420 && paused, "seek while paused");
    toggle();
    out << "SMTC " << updateTransport(wnd, current.id, current.name, current.by, playing()) << endl;
    test(wait(3500, [] { return paused.load(); }) && positionMs == 0, "resume and reach end");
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
    auto z = findHit(L + 55, top + 441);
    test((bool)z.click, "shelf action");
    test(IsWindowVisible(wnd), "visible");
    save();
    likes.clear();
    playlists.clear();
    recent.clear();
    restore();
    test(likes.size() == 1 && playlists.at(L"Тест").size() == 1 && recent.size() == 1,
         "restore favorites, playlist and history");
    test(loadJson(root / L"library.json").get<List>().size() == 1, "restore library file");
    PROCESS_MEMORY_COUNTERS_EX stats{};
    GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS *)&stats, sizeof stats);
    out << "Working set after playback MiB " << stats.WorkingSetSize / 1048576. << endl;
    // Exercise the same request dispatcher and UI handlers without a real account.
    atomic<bool> played = false, sdkPlayed = false;
    spotify.fixture = [&](S path, W verb, J data) -> J {
        if (path.starts_with("search?"))
            return J::parse(
                R"({"tracks":{"items":[{"uri":"spotify:track:1","name":"Example","duration_ms":3000}]}})");
        if (path.starts_with("me/player?additional_types="))
            return J::parse(
                R"({"device":{"name":"Phone","id":"phone"},"is_playing":true,"item":{"uri":"spotify:track:2"}})");
        if (path == "me/player/devices")
            return J::parse(
                R"({"devices":[{"name":"Spotiblood","id":"test","type":"Computer","is_active":true}]})");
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
    toggle();
    test(!running && engine->sync().at("commands").back() == "pause", "pause via SDK");
    sdkEvent("state/1/0/1400/3000");
    test(!running && positionMs == 1400, "Web Playback paused position");
    poll();
    test(wait(3000, [] { return !fetching; }) && chosen == L"sdk-device" && current.id == L"spotify:track:1",
         "ignore phone while browser is selected");
    toggle();
    test(!running && engine->sync().at("commands").back() == "resume", "resume waits for SDK progress");
    sdkEvent("state/1/1/1450/3000");
    sdkEvent("state/1/1/1900/3000");
    sdkTick(GetTickCount64() + 5000);
    test(!running && positionMs == 1900, "stale clock stops when SDK is silent");
    skip(1);
    test(engine->sync().at("commands").back() == "next", "skip via SDK");
    shutdownSDK();
    closeToTray = false;
    SendMessageW(wnd, WM_CLOSE, 0, 0);
    test(!IsWindow(wnd) && !inTray, "disabled tray setting exits on close");
    return failures;
}
