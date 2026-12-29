#define NOMINMAX
#include <windows.h>
#include <SystemMediaTransportControlsInterop.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Media.h>
#include <string>
using namespace winrt;
using namespace Windows::Media;
// The system transport session is initialized lazily at first playback.
bool updateTransport(HWND window, const std::wstring &id, const std::wstring &title, const std::wstring &artist,
                     bool playing) noexcept {
    static SystemMediaTransportControls session{nullptr};
    static std::wstring previous;
    static bool active = false, failed = false;
    if (failed || (!session && id.empty()))
        return false;
    try {
        if (!session) {
            auto factory =
                get_activation_factory<SystemMediaTransportControls, ISystemMediaTransportControlsInterop>();
            check_hresult(
                factory->GetForWindow(window, guid_of<SystemMediaTransportControls>(), put_abi(session)));
            session.IsPlayEnabled(true);
            session.IsPauseEnabled(true);
            session.IsNextEnabled(true);
            session.IsPreviousEnabled(true);
            session.ButtonPressed(
                [window](auto &&, SystemMediaTransportControlsButtonPressedEventArgs const &event) {
                    using Key = SystemMediaTransportControlsButton;
                    int key = 0;
                    switch (event.Button()) {
                    case Key::Play:
                        key = 1;
                        break;
                    case Key::Pause:
                        key = 2;
                        break;
                    case Key::Next:
                        key = 3;
                        break;
                    case Key::Previous:
                        key = 4;
                        break;
                    default:
                        break;
                    }
                    if (key)
                        PostMessageW(window, WM_APP + 5, key, 0);
                });
        }
        if (previous == id && active == playing)
            return true;
        session.IsEnabled(!id.empty());
        if (previous != id) {
            auto info = session.DisplayUpdater();
            info.ClearAll();
            if (!id.empty()) {
                info.Type(MediaPlaybackType::Music);
                info.MusicProperties().Title(title);
                info.MusicProperties().Artist(artist);
            }
            info.Update();
        }
        session.PlaybackStatus(id.empty() ? MediaPlaybackStatus::Closed
                               : playing  ? MediaPlaybackStatus::Playing
                                          : MediaPlaybackStatus::Paused);
        active = playing;
        previous = id;
        return true;
    } catch (...) {
        failed = true;
        return false;
    }
}
