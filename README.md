# Spotiblood

An unofficial Spotify player for Windows. Search for music, open your Liked Songs and playlists, and listen right on your PC. When you close the window, the music keeps playing and Spotiblood stays in the system tray next to the clock.

[Download the installer](https://github.com/Jonahamore/Spotiblood/releases/latest/download/Spotiblood-Setup.exe) · [Sign in to Spotify](#sign-in-to-spotify) · [Features](#features) · [Build from source](#build-from-source)

![The Spotiblood home screen with its burgundy theme](windows/preview.png)

## What you need

- **Windows 10 (version 1809 or later) or Windows 11, 64-bit.**
- **Spotify Premium.** Use the same account you normally use for Spotify.
- **Google Chrome or Microsoft Edge.** Spotiblood plays audio through the browser in the background. The Spotify desktop app is optional.

## Install

1. Open the latest release and download **Spotiblood-Setup.exe** under **Assets**. [Latest release](https://github.com/Jonahamore/Spotiblood/releases/latest)
2. Open the downloaded file, click **Install**, and wait for setup to finish. The installer adds Spotiblood to the Start menu.
3. Open Spotiblood from the Start menu or leave the launch option checked at the end of setup.

Windows may show a publisher warning because the installer is unsigned. To update, right-click the Spotiblood icon next to the clock, choose **Exit** (`Выход`), and run the new installer over your existing copy.

<a name="как-войти-в-spotify"></a>

## Sign in to Spotify

The first time you use Spotiblood, set up a personal connection in Spotify's developer dashboard. You'll use the **Client ID** from that setup to sign in. The Russian button labels below match the app.

1. In Spotiblood, click **Connect Spotify** (`Подключить Spotify`), then **Open Dashboard** (`Открыть Dashboard`). In your browser, sign in with your Spotify Premium account. [Spotify Developer Dashboard](https://developer.spotify.com/dashboard)
2. On the dashboard, click **Create app**. Enter a name and description, such as `Spotiblood` and `Music player for personal use`. If Spotify asks for an access tier, choose **Personal**.
3. Paste the address below into **Redirect URIs**. Click **Add** if the dashboard shows that button. If there is a list of APIs, select **Web API** and **Web Playback SDK**. Click **Save**.

   ```text
   http://127.0.0.1:43821/callback
   ```

4. Open **Settings** for the app you just created in the Spotify dashboard. Copy the 32-character **Client ID**, then return to Spotiblood and paste it into the field below the address.
5. Click **Sign in with Spotify** (`Войти через Spotify`) and approve access in your browser. Enter your password on Spotify's website. Once your library appears in Spotiblood, find a song and press **Play**.

Spotiblood remembers your sign-in. If you already have a Personal app in the dashboard, you can use it for Spotiblood. Open its settings, add the same address under **Redirect URIs**, and copy its **Client ID**. [Spotify Personal access](https://developer.spotify.com/personal/documentation/web-api/concepts/access-tiers)

<details>
<summary>See the sign-in screen</summary>

![The first sign-in screen showing the Client ID field and the redirect address](docs/windows-login.png)

</details>

### Troubleshoot sign-in and sound

| What you see | What to do |
| --- | --- |
| The browser shows `Invalid redirect URI` | Make sure the address under **Redirect URIs** matches step 3 exactly, then save it in the Spotify dashboard. |
| Spotify rejects the sign-in | Check that you signed in to the Premium account you used to create the app and copied its **Client ID**. |
| Your library loads but you hear no sound | Go to **Settings** (`Настройки`) → **Sound on this PC** (`Звук на этом ПК`) → **Launch with a window** (`Запуск с окном`). If the browser shows an **Enable sound** button (`Включить звук`), click it. |

## Features

- Browse your Liked Songs, recently played tracks, playlists, albums, artists, and podcasts.
- Search for music by name or open a Spotify link. When you play a song from search, **Smart Mix** (`Умный микс`) suggests up to 15 tracks to play next. You can choose a genre or turn Smart Mix off.
- Manage the queue, repeat, and Spotify Connect devices. The **Previous** button restarts the current song. If you press it in the first three seconds, it plays the previous track.
- Keep listening after closing the window. You can turn this off in Settings. To quit the player completely, choose **Exit** (`Выход`) from the system tray menu.

![Liked Songs in Spotiblood](docs/windows-liked.png)

### Keyboard shortcuts

| Keys | Action |
| --- | --- |
| `Space` | Play or pause |
| `Ctrl` + `L` | Search |
| `Ctrl` + `←` / `→` | Previous or next track |
| `←` / `→` | Skip backward or forward by 5 seconds |
| `Q` | Queue |
| `P` | Now playing |

### Play a custom sound from the logo

Right-click the droplet in the upper-left corner to open `%LOCALAPPDATA%\Spotiblood\Sounds`. Put a short file named `logo.mp4` with an AAC audio track in that folder. To play it, click the droplet ten times within three seconds.

## Uninstall

Quit Spotiblood using **Exit** (`Выход`) in the system tray. Open **Windows Settings → Apps → Installed apps → Spotiblood → Uninstall** or run **Spotiblood-Uninstall.exe** from the release page. Both open the same uninstaller. Your settings and custom sound file are stored in `%LOCALAPPDATA%\Spotiblood`.

## Build from source

The interface is written in C++20 with Win32 and Direct2D. Playback uses the Spotify Web Playback SDK.

Install Visual Studio Build Tools with **Desktop development with C++** and the **Windows SDK**. Run these commands in PowerShell from the repository root.

```powershell
cd windows
.\build.cmd
.\verify.ps1
```

The build creates `out\Spotiblood.exe` in the repository root. To build the installer, install Inno Setup 6 and run `ISCC.exe Spotiblood.iss` from the `windows` folder. [Technical details and additional checks in Russian](windows/README.md)

## License and credits

The Windows project is maintained by [Jonahamore](https://github.com/Jonahamore).

Spotiblood is a fork of Bloodify, a macOS player by awesamarth. The repository includes the original macOS source and documentation. [Bloodify](https://github.com/awesamarth/bloodify) · [macOS documentation](BLOODIFY.md)

Spotiblood is an independent project released under the MIT License. [License](LICENSE) · [Third-party notices](NOTICE)
