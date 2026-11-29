# Local data and permissions

WinIsland has no account, telemetry service or cloud backend. It does not send clipboard history, notifications or media metadata to a network service. Opening an app pin or http/https link intentionally launches its target; that target has its own privacy behavior.

| Data | Behavior |
| --- | --- |
| Clipboard | Off each launch. Explicit opt-in; text only, at most 15 entries and 2,048 UTF-16 units per entry. Memory only. |
| Notifications | Off each launch. Requires MSIX identity and Windows permission. New events only; bounded memory. No text logging or persistence. Unavailable in public Setup/portable builds. |
| Media | Windows sessions provide playback status, metadata and bounded artwork. No foreground-window guessing or audio recording. |
| Audio visualization | Reads output peak levels while eligible media is visible. No PCM or microphone recording. |
| Preferences | Saved in `%LocalAppData%\WinIsland\settings.ini`. |
| Pins | Explicit targets saved in `%LocalAppData%\WinIsland\pins.json`. |
| Shelf | Up to eight file/folder references in memory. Adding/removing entries does not copy/delete the files. Dragging a reference to another app intentionally shares it with that app. |

Uninstall preserves settings and pins. Delete the WinIsland folder in LocalAppData to reset them. Public Setup registers no automatic startup or automatic updater.

Diagnostic mode reports package/API access state and error codes, not notification text. Review screenshots/diagnostics for private desktop information before sharing.
