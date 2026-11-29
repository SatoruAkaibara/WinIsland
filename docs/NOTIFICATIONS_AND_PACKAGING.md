# Notification previews and developer MSIX packaging

The public Setup and portable ZIP run without package identity and cannot provide notification previews. See INSTALL.md for normal installation. The workflow below is for developers on disposable test machines; temporary self-signed kits are not the public download.

## Development certificate lifecycle

`scripts/build-dev-package.ps1` creates a 14-day RSA/SHA-256 code-signing certificate with a non-exportable private key, uses it to sign the MSIX, exports **only the public CER**, writes the test kit and removes its personal-store certificate in a finally block. No PFX/private key is uploaded. Each run has a new certificate, so subsequent test builds can require reviewing/trusting a new signer. This is development distribution; stable public distribution needs a durable trusted publisher identity.

`scripts/test-msix-install.ps1` is restricted to disposable GitHub Actions runners. It imports the public certificate into Trusted People, installs, checks package identity, then removes its installation and trust entry. No user PC is modified by CI. Remove the temporary certificate from your PC after testing using the exact thumbprint in INSTALL.md. Never put this test signer in Trusted Root Certification Authorities.

## Preview behavior

After launching an installed package, choose **Notification previews** from the tray menu. The feature starts off at every launch and requests Windows permission only when enabled. Denial leaves it off. Disable the option to revoke the listener subscription and clear all queued preview text in memory. Windows permission itself is controlled through Windows Settings.

Only new NotificationChanged events are consumed after enablement. Existing Notification Center history is not imported. Access status is checked before reading an event's notification, on preview expiry and when opening the menu. No notification text is logged, saved, sent over a network or forwarded to another person. Dismissing a preview does not dismiss or delete the Windows notification.

The preview queue holds at most eight notices. If full, it preserves the notice being read and discards the oldest pending notice. Repeated IDs update in place. Each visible notice receives 4.5 seconds; hovering pauses its remaining time, and fullscreen hiding pauses unseen previews. Windows removal events remove matching queued previews. Application names, titles and bodies are bounded to 64/128/256 UTF-16 units respectively. The native event buffer is also bounded to 32 coalesced IDs.

Current previews use a source-name initial tile. Actual source app logo extraction is not implemented. Only generic toast text bindings are supported. There is no notification history UI, inline reply, sync service or notification-clearing API call. The explicit Open action can activate the source AppInfo identity.

## Create an MSIX on Windows

Install a Windows 11 SDK with MakeAppx. First build the app using the normal CMake/MSVC instructions. In Developer PowerShell, from the project root:

```powershell
.\scripts\build-msix.ps1 -Executable .\build\Release\WinIsland.exe
```

Or pass a full path to the supplied cross-compiled executable. The script stages that executable, package logos, manifest and third-party notices under `build-msix/staging`, then invokes MakeAppx. It does not install the app or modify any certificate store. Without signing options, the result is an **unsigned package**, not an install-ready release.

The manifest declares:

| Declaration | Purpose |
| --- | --- |
| Windows.Desktop, minimum 10.0.22000.0 | Windows 11 desktop target |
| packagedClassicApp / mediumIL | Run the normal native desktop executable |
| runFullTrust | Required for the desktop package model |
| userNotificationListener (uap3) | Allow requesting notification access |
| globalMediaControl (uap7) | Allow Windows media session access in the package |

The default development identity is `WinIsland.Desktop`, publisher `CN=WinIslandDev`. This is a project development identity, not a Microsoft Store listing or an assigned publisher identity. Change the publisher when using your own signing certificate.

## Optional signing

If you already have an appropriate signing certificate in your CurrentUser Personal certificate store, pass its thumbprint and exact subject:

```powershell
.\scripts\build-msix.ps1 `
  -Executable .\build\Release\WinIsland.exe `
  -Publisher "CN=YourPublisher" `
  -CertificateThumbprint "YOUR_40_HEX_CHARACTER_THUMBPRINT"
```

The script verifies the certificate subject matches the publisher and uses SignTool with SHA-256. Certificate creation, trust configuration and installation are separate steps. It never creates, installs or trusts a certificate automatically. The test machine must trust the signer before installing a signed development package.

Quit any portable copy first: the single-instance guard is shared, so an already-running portable process would prevent the packaged process from opening. Launch the installed app from its registered Start menu entry, then enable previews in its tray menu and complete the Windows permission prompt. Running the portable executable outside the installed package still has no package identity.

## Required validation

Run MakeAppx schema validation, signing verification, installation and launch on Windows. Test permission grant/denial/revocation, new and removed toasts, hover timing, fullscreen pause, message floods, shutdown during access request and restart with the option off. Normal notifications must appear without taking foreground focus. Explicit permission/tray/error dialogs may activate their UI.

The earlier v0.4 CI workflow built with MSVC, passed Windows/Linux tests and created an unsigned MSIX. v0.5 adds signed-package installation/identity tests. Do not claim that a parsed XML file proves the package installs or that compilation proves notification access works.

Primary references: [notification listener](https://learn.microsoft.com/en-us/windows/apps/develop/notifications/app-notifications/notification-listener), [capability declarations](https://learn.microsoft.com/en-us/windows/apps/package-and-deploy/app-capability-declarations), and [manual desktop packaging](https://learn.microsoft.com/en-us/windows/msix/desktop/desktop-to-uwp-manual-conversion).
