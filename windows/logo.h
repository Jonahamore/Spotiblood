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
void logoClick() {
    if (!logoClicks.tap(GetTickCount64())) {
        if (page.page != Home)
            go({Home});
        return;
    }
    if (logoBusy)
        return;
    auto file = soundFolder() / L"logo.mp4";
    error_code ec;
    if (!fs::is_regular_file(file, ec)) {
        tell(L"Положи logo.mp4 в Sounds. Правый клик по капле откроет папку.");
        return;
    }
    if (!vol()) {
        tell(L"Звук выключен. Увеличь громкость в Spotiblood.");
        return;
    }
    logoFrames = 0;
    logoBusy = true;
    try {
        thread([path = file.wstring(), level = vol()] {
            auto frames = playLogoFile(path, level);
            post([frames] {
                logoBusy = false;
                logoFrames = frames;
                if (!frames)
                    tell(L"Не удалось воспроизвести logo.mp4. Проверь звук и аудиодорожку AAC.");
            });
        }).detach();
    } catch (...) {
        logoBusy = false;
        tell(L"Не удалось запустить звук");
    }
}
