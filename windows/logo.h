#pragma once
unsigned long long playLogoFile(const W &path, int volume) noexcept;
struct LogoClicks {
    unsigned clicks = 0;
    ULONGLONG first = 0, last = 0;
    bool tap(ULONGLONG now) {
        if (!clicks || now - last > 500 || now - first > 3000) {
            first = now;
            clicks = 0;
        }
        last = now;
        if (++clicks != 10)
            return false;
        clicks = 0;
        return true;
    }
} logoClicks;
constexpr Box logoBox{9, 5, 48, 48};
bool logoDown = false, logoBusy = false;
unsigned long long logoFrames = 0;
fs::path soundFolder() {
    return root / L"Sounds";
}
void openSoundFolder() {
    auto folder = soundFolder();
    error_code ec;
    fs::create_directories(folder, ec);
    if (ec || INT_PTR(ShellExecuteW(wnd, L"open", folder.c_str(), nullptr, nullptr, SW_SHOWNORMAL)) <= 32)
        tell(L"Не удалось открыть папку Sounds");
}
fs::path customLogoSound() {
    for (const auto *name : {L"logo.mp3", L"logo.mp4"}) {
        auto file = soundFolder() / name;
        error_code error;
        if (fs::is_regular_file(file, error))
            return file;
    }
    return {};
}
void logoClick() {
    if (!logoClicks.tap(GetTickCount64())) {
        if (page.page != Home)
            go({Home});
        return;
    }
    if (logoBusy)
        return;
    if (!vol()) {
        tell(L"Звук выключен. Увеличь громкость в Spotiblood.");
        return;
    }
    logoFrames = 0;
    logoBusy = true;
    try {
        thread([path = customLogoSound().wstring(), level = testing ? 0 : vol()] {
            auto frames = playLogoFile(path, level);
            post([frames] {
                logoBusy = false;
                logoFrames = frames;
                if (!frames)
                    tell(L"Не удалось воспроизвести звук логотипа. Проверь аудиовыход и формат файла.");
            });
        }).detach();
    } catch (...) {
        logoBusy = false;
        tell(L"Не удалось запустить звук");
    }
}
