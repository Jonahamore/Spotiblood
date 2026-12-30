#define UNICODE
#define _UNICODE
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shlobj.h>
#include <string>
#include <filesystem>
namespace fs = std::filesystem;
using W = std::wstring;

// Inno's generated uninstaller needs its matching .dat and must stay in the
// installation directory. Only launch the current user's registered copy.
fs::path findUninstaller() {
    constexpr auto key = L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Spotiblood.Windows_is1";
    wchar_t raw[32768]{};
    DWORD bytes = sizeof(raw);
    if (RegGetValueW(HKEY_CURRENT_USER, key, L"UninstallString", RRF_RT_REG_SZ, nullptr, raw, &bytes) !=
        ERROR_SUCCESS)
        return {};
    W path(raw);
    if (path.size() > 2 && path.front() == L'"' && path.back() == L'"')
        path = path.substr(1, path.size() - 2);
    PWSTR home = nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &home)))
        return {};
    auto folder = fs::path(home) / L"Programs" / L"Spotiblood";
    CoTaskMemFree(home);
    fs::path exe(path);
    if (_wcsicmp(exe.parent_path().c_str(), folder.c_str()) != 0)
        return {};
    auto name = exe.filename().wstring();
    if (name.size() != 12 || name.substr(0, 5) != L"unins" || name.substr(8) != L".exe" ||
        name.substr(5, 3).find_first_not_of(L"0123456789") != W::npos)
        return {};
    auto log = exe;
    log.replace_extension(L".dat");
    if (!fs::is_regular_file(exe) || !fs::is_regular_file(log))
        return {};
    return exe;
}
int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR args, int) {
    const bool checkOnly = wcscmp(args, L"--check") == 0;
    try {
        auto exe = findUninstaller();
        if (!exe.empty()) {
            if (checkOnly)
                return 0;
            STARTUPINFOW startup{sizeof(STARTUPINFOW)};
            PROCESS_INFORMATION process{};
            if (CreateProcessW(exe.c_str(), nullptr, nullptr, nullptr, FALSE, 0, nullptr,
                               exe.parent_path().c_str(), &startup, &process)) {
                CloseHandle(process.hThread);
                CloseHandle(process.hProcess);
                return 0;
            }
        }
    } catch (...) {
    }
    if (!checkOnly)
        MessageBoxW(nullptr,
                    L"Не найден установленный Spotiblood или его деинсталлятор. Проверь «Параметры Windows → "
                    L"Приложения → Установленные приложения».",
                    L"Удаление Spotiblood", MB_OK | MB_ICONINFORMATION);
    return 1;
}
