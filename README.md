# Spotiblood 🩸

Spotiblood is a Windows fork of Bloodify, an unofficial Spotify player, built for fast startup, responsive controls, and low memory use.

[Download the installer](https://github.com/Jonahamore/Spotiblood/releases/latest/download/Spotiblood-Setup.exe) · [Sign in to Spotify](#sign-in-to-spotify) · [Set up audio](#play-without-a-browser) · [Features](#features) · [Build from source](#build-from-source)

![The Spotiblood home screen with its burgundy theme](windows/preview.png)

## What's new in 0.7.0

Spotiblood now uses **Spotify Soloist** by default. After [pairing your PC](#play-without-a-browser), you can close your browser and the Spotify app. Spotiblood also frees memory used by the window and album covers when you send it to the system tray.

[Release notes and memory measurements](https://github.com/Jonahamore/Spotiblood/releases/tag/v0.7.0)

## What you need

- **Windows 10 (version 1809 or later) or Windows 11, 64-bit.**
- **Spotify Premium.** Use the same account you normally use for Spotify.
- **[Spotify Soloist for Windows x86_64](https://developer.spotify.com/personal/documentation/soloist/reference/downloads-and-updates)** for playback without a browser. You need the Spotify app on a computer or phone for the initial pairing.

## Install

1. Open the latest release and download **Spotiblood-Setup.exe** under **Assets**. [Latest release](https://github.com/Jonahamore/Spotiblood/releases/latest)
2. Open the downloaded file, click **Install**, and wait for setup to finish. The installer adds Spotiblood to the Start menu.
3. Open Spotiblood from the Start menu or leave the launch option checked at the end of setup.

Windows may show a publisher warning because the installer is unsigned. To update, close the Spotiblood window with **X**. If the player keeps running, look for the droplet next to the clock or under **Show hidden icons**. Right-click it, choose **Exit** (`Выход`), then run the new installer over your existing copy.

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
5. Click **Sign in with Spotify** (`Войти через Spotify`) and approve access in your browser. Enter your password on Spotify's website. Once your library appears, follow the audio setup below.

Spotiblood remembers your sign-in. If you already have a Personal app in the dashboard, you can use it for Spotiblood. Open its settings, add the same address under **Redirect URIs**, and copy its **Client ID**. [Spotify Personal access](https://developer.spotify.com/personal/documentation/web-api/concepts/access-tiers)

<details>
<summary>See the sign-in screen</summary>

![The first sign-in screen showing the Client ID field and the redirect address](docs/windows-login.png)

</details>

### Play without a browser

Spotiblood 0.7 uses [Spotify Soloist](https://developer.spotify.com/personal/documentation/soloist) by default. A browser handles sign-in and setup. You can close it while you listen.

1. [Download Soloist for Windows x86_64](https://developer.spotify.com/personal/documentation/soloist/reference/downloads-and-updates). Extract the ZIP to a folder you plan to keep. Spotify distributes this component separately.
2. Open **Settings** (`Настройки`) → **Sound on this PC** (`Звук на этом ПК`) → **Without a browser** (`Без браузера`). Click **Select soloist.exe** (`Выбрать soloist.exe`) and select the extracted file. Skip this step if Spotiblood already found it.
3. [Generate your own Soloist key](https://developer.spotify.com/dashboard/soloist). Click **Enter key** (`Ввести ключ`), paste it into the Soloist window and press Enter. The key stays hidden as you paste. If you saved one before, click **Start Soloist** (`Запустить Soloist`).
4. In the Spotify desktop or mobile app on the same network, select **Spotiblood PC** in the devices menu. Use the same Spotify account. After pairing you can quit Spotify and play tracks in Spotiblood.

Upgrading from 0.6 keeps your library sign-in. If you used browser playback, Spotiblood now selects Soloist by default. To keep using Chrome or Edge without a Soloist key, choose **Via browser** (`Через браузер`) under **Settings → Sound on this PC**.

### Troubleshoot sign-in and sound

| What you see | What to do |
| --- | --- |
| The browser shows `Invalid redirect URI` | Make sure the address under **Redirect URIs** matches step 3 exactly, then save it in the Spotify dashboard. |
| Spotify rejects the sign-in | Check that you signed in to the Premium account you used to create the app and copied its **Client ID**. |
| Your library loads but you hear no sound | Check the status under **Settings → Sound on this PC**. If prompted, [pair Spotiblood PC](https://developer.spotify.com/personal/documentation/soloist/concepts/authentication) again. |
| Soloist reports an expired build | [Get a fresh Windows archive](https://developer.spotify.com/personal/documentation/soloist/reference/downloads-and-updates), extract it and use **Change file** (`Сменить файл`). Spotify limits each build to 90 days. |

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

### Play the logo sound

Click the droplet in the upper-left corner ten times within three seconds to play the bundled MP3. To use your own sound, right-click the droplet and put `logo.mp3` in the folder that opens. A `logo.mp4` file with AAC audio still works when there is no `logo.mp3`.

## Uninstall

Quit Spotiblood using **Exit** (`Выход`) in the system tray. Open **Windows Settings → Apps → Installed apps → Spotiblood → Uninstall** or run **Spotiblood-Uninstall.exe** from the release page. Both open the same uninstaller. Your settings and custom sound file are stored in `%LOCALAPPDATA%\Spotiblood`.

## Build from source

The interface is written in C++20 with Win32 and Direct2D. Playback uses the signed Spotify Soloist executable with a loopback WebSocket for controls. The Spotify Web Playback SDK remains available as an optional mode.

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
