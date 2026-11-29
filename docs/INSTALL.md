# Install WinIsland 0.8.0 Preview

Requires Windows 11 (build 22000 or later), Intel/AMD x64 and a working Direct3D 11 graphics driver. Native ARM64 builds are not supplied.

## Recommended: Setup

Download **WinIsland-0.8.0-Setup-x64.exe** from the official GitHub release. Open it, complete Setup and launch WinIsland from Start. Setup installs under your account's Programs folder, creates a Start menu shortcut and registers an uninstaller. A desktop shortcut is optional. It does not request administrator access, enable startup, install fonts, import certificates or modify Windows security settings.

Quit older portable or packaged copies first using their tray menu. Only one normal instance can run. Setup does not replace a developer MSIX; uninstall that separately through Windows Settings if you choose to migrate.

This preview is unsigned. An unknown-publisher warning is possible. If Windows, your browser or your organization's policy blocks it, leave protections enabled and wait for trusted signing. A checksum verifies file identity, not publisher trust or a security guarantee.

## Portable alternative

Download **WinIsland-0.8.0-Portable-x64.zip**, right-click it, select **Extract all**, and open **WinIsland.exe** from the extracted folder. Running from inside the ZIP is not supported. Portable mode creates no Start menu entry.

## First launch

The island starts hidden when idle. Hover at the top-center edge of the selected display for 120 ms to reveal the compact pill, then keep hovering to expand. Click or scroll to open immediately. The tray icon may be inside the **^** menu; choose **Open island** or **Settings** to turn off **Hide when idle**.

Start playback in a Windows-compatible player to populate Media. Clipboard capture starts off each launch and must be explicitly enabled. Notification previews require a separately packaged MSIX and are unavailable in this standard installer/portable build.

## Updates and removal

Quit WinIsland and run a newer Setup to update in place. There is no automatic updater. Remove it through **Settings → Apps → Installed apps → WinIsland Preview → Uninstall**. Settings and pins remain in `%LocalAppData%\WinIsland`; delete that folder yourself only if you want to reset them. Clipboard history and shelf references are not saved across app launches.

## Verify a download

Download **SHA256SUMS.txt** from the same release. In PowerShell in your Downloads folder:

```powershell
Get-FileHash .\WinIsland-0.8.0-Setup-x64.exe -Algorithm SHA256
```

Compare the complete hash with the corresponding line. For the portable ZIP, use its filename instead. Files are attached directly to GitHub Releases; no Actions account or development certificate is needed.

## Troubleshooting

- **Nothing appears:** check the tray icon, try Open island, then check the selected monitor and Hide when idle setting. Fullscreen apps suppress it.
- **Start opens nothing:** quit an older running copy from its tray menu first.
- **Media is empty:** the player must publish Windows media sessions; foreground-window guessing is not used.
- **Graphics error:** update your graphics driver and confirm Windows 11 is installed.
- **Notifications unavailable:** expected in the standard installer and portable build.

Report reproducible problems through GitHub Issues. Do not include private clipboard/notification text or personal paths.
