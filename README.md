# WinIsland

A small native island for Windows 11: media controls, a Pomodoro timer, clipboard history, app pins and a file shelf at the top of your screen.

**0.8.0 preview · Windows 11 · Intel/AMD x64**

## Download and install

**[Download WinIsland Setup](https://github.com/SatoruAkaibara/WinIsland/releases/download/v0.8.0-preview.1/WinIsland-0.8.0-Setup-x64.exe)**

1. Download and open **WinIsland-0.8.0-Setup-x64.exe** from the [release page](https://github.com/SatoruAkaibara/WinIsland/releases/tag/v0.8.0-preview.1).
2. Complete Setup, then open **WinIsland** from Start. Installation is for your Windows account and does not require administrator access.
3. Move your pointer to the **top-center edge** of your screen. The pill appears after a short hover; keep hovering or click to expand it.

The island starts hidden when idle. Its tray icon is in the notification area, sometimes under the **^** overflow menu. Right-click it for **Open island**, **Settings** and **Quit**.

This preview installer is **unsigned**. Windows or your browser may warn about an unknown publisher or block it. Do not disable Windows protections or install a certificate to use this download. If your security policy blocks it, wait for a trusted signed release.

Prefer no installation? [Download the portable ZIP](https://github.com/SatoruAkaibara/WinIsland/releases/download/v0.8.0-preview.1/WinIsland-0.8.0-Portable-x64.zip), choose **Extract all**, then open **WinIsland.exe**. [Installation help and checksums](docs/INSTALL.md).

## Features

| Feature | How to use it |
| --- | --- |
| Media | Play something in an app that supports Windows media sessions. Control playback, switch sources or seek when the player allows it. |
| Pomodoro | Start a focus timer; use presets or +/− to change its duration. |
| Clipboard | Enable capture explicitly. Recent text copies stay in memory and disappear when the app closes. |
| Apps | Pin apps and links, or drag files onto Shelf. Removing a shelf entry leaves the original file intact. |

Use tabs or scroll through **Media → Pomodoro → Clipboard → Apps**. Scrolling over clipboard, pin or shelf rows changes their pages. Panels keep their state when switching.

**Hide when idle** defaults on. Playing media or a running timer keeps the island visible; fullscreen apps suppress it. Change monitor, theme, motion and hover behavior in Settings.

## Preview limits and privacy

- This is an early preview. Automated Windows rendering/input checks and model tests passed for the v0.8 runtime. Physical hover/drag behavior, two real media providers and actual monitor/DPI changes still need wider desktop testing. [Validation details](docs/BUILD_VERIFICATION.md).
- **Notification previews are unavailable in the standard installer and portable ZIP.** They require MSIX package identity. The temporary developer-signed MSIX is a developer test tool, not the public installation path.
- No accounts, telemetry or cloud backend. Clipboard and notification text are not sent over a network or saved to history files. Preferences and explicit pins are saved locally. [Privacy details](docs/PRIVACY.md).
- No Apple fonts are included. Windows fonts are used unless you provide appropriately licensed optional fonts.

To update, quit WinIsland and run the newer installer. To remove it, use **Settings → Apps → Installed apps → WinIsland Preview → Uninstall**. Preferences are kept for reinstalling.

## Build and contribute

Native C++20, Win32, Direct2D and DirectComposition. No browser runtime.

Install Visual Studio 2022 with Desktop development with C++, CMake and a Windows 11 SDK:

```powershell
cmake -S . -B build -A x64 -DBUILD_TESTING=ON
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
.\build\Release\WinIsland.exe
```

On Linux, run `sh scripts/test-core.sh` for portable models. These tests do not validate the Windows UI. Read [architecture](docs/ARCHITECTURE.md), [Windows checklist](docs/WINDOWS_CHECKLIST.md) and [handoff](HANDOFF.md) before changing platform behavior.

Report bugs through [GitHub Issues](https://github.com/SatoruAkaibara/WinIsland/issues). Include Windows version, scaling and reproduction steps. Remove personal notification text, file paths and clipboard content from screenshots/logs.

MIT licensed. See [LICENSE](LICENSE) and [third-party notices](THIRD_PARTY_NOTICES.txt).
