# Windows validation checklist

**Status: interactive Windows desktop checks not performed.** Cross-compilation/PE checks and native Windows MSVC/tests/unsigned MSIX creation passed. The CI run (see BUILD_VERIFICATION.md) records native build results; interactive items below remain outstanding. This is the required next verification step. Record actual build/driver/display details and observed results here when completed.

## Compile and launch

- [x] Configure/build Release x64 with VS 2022/Windows SDK on GitHub Actions; compiler/linker logs retained.
- [ ] Run CTest in Release, then launch `WinIsland.exe` on an interactive Windows 11 desktop.
- [ ] Confirm the embedded manifest requests `asInvoker` and PerMonitorV2 DPI awareness.
- [ ] Launch a second copy; verify only one island and tray icon remain.
- [ ] Quit through the tray; verify the process, icon, hooks and timers are gone.
- [ ] Restart Explorer; verify the tray icon returns without duplicates.

## Interaction and geometry

- [ ] Type in Notepad, hover the island, operate Start/Pause/Reset, then continue typing. Confirm the editor retains focus.
- [ ] Put another app under the maximum 480 × 200 host canvas. Click outside the visible capsule and inside its empty rounded corners; confirm the underlying app receives input. Repeat while the shape is animating and with apps from other processes.
- [ ] Verify hover expansion after 300 ms and collapse after 450 ms outside. Rapidly reverse direction mid-animation; inspect for flashes, clipping and abrupt snaps.
- [ ] Check the three tabs, partial wheel deltas, Shift+wheel, clipboard pagination and all five themes.
- [ ] Check reduced-motion behavior and changes to Windows animation preferences.
- [ ] Confirm right-click popup dismissal, foreground restoration, keyboard selection from the tray, and the intentional launch behavior of Files/Settings.

## Timer and clipboard

- [ ] Verify pause/resume, bounds at 1/90 minutes, presets, reset, skips, four completed focus sessions and long-break selection.
- [ ] Sleep/resume with a timer running; compare with a real clock. Confirm one completion sound, no repeated completion, and a stopped next phase.
- [ ] Clipboard starts disabled. Enable it, copy plain text, emoji and non-Latin text from multiple apps; verify ordering, deduplication and exact copies back to the clipboard.
- [ ] Copy 16+ entries; confirm only 15 survive. Copy oversized text and an image; confirm they are skipped without altering the system clipboard.
- [ ] Hold the clipboard open in another app; verify retries stop rather than polling indefinitely.
- [ ] Copy a saved entry back; verify its own clipboard update does not loop or create a duplicate.
- [ ] Clear history, disable capture, quit and restart; verify no history is restored or written to disk.

## Displays, fullscreen and graphics

- [ ] Check 100%, 125%, 150% and 200% display scaling, including mixed-DPI monitors and negative monitor coordinates.
- [ ] Make an app active on another monitor, choose Move to active monitor, and verify correct placement and size.
- [ ] Disconnect a monitor and change display resolution. Check the island remains visible and centered.
- [ ] Enter/exit borderless video fullscreen and a game. Confirm hiding only on the island's monitor and returning without stealing focus. Explicitly test exclusive fullscreen.
- [ ] Check driver/device loss and sleep/resume recovery. Observe whether the swap-chain wait handle ever stalls.
- [ ] Measure actual transition pacing at available refresh rates; record hardware and traces. Do not infer 360 Hz from solver tests.

## Performance measurements

- [ ] Idle for at least 60 seconds with timer/clipboard off and pointer away. Measure CPU time delta and verify no periodic frame submission.
- [ ] Measure private bytes and working set at startup, settled idle, timer active, repeated expansion and after 15 clipboard items. Record GPU allocation separately.
- [ ] Repeat transitions and enable/disable clipboard capture; check for resource/handle growth.
- [ ] Profile foreground-location event traffic during window dragging and games. The current global location hook filters after delivery; optimize if overhead is material.

UI Automation providers, keyboard access to all in-island controls and high-contrast adaptation are not implemented yet. Add them before treating the app as a broadly usable release.

## Pins and shelf (v0.2)

- [ ] First launch creates a valid pins.json only if absent. Check Files/Notepad defaults and edit/reload flow.
- [ ] Test 12 pins, pagination, Unicode names, long targets, folder/executable/URL launches, missing icons and spring hover scales.
- [ ] Reload invalid, oversized and partially saved JSON; verify last valid pins survive and the app does not crash.
- [ ] Stage files/folders from Explorer, including Unicode names and batches. Confirm no source files move or disappear.
- [ ] Stage eight files, then reject a ninth or invalid batch without partial changes.
- [ ] Drag a staged file into Explorer, a browser upload field and an attachment target. Confirm COPY-only behavior, cancellation with Escape, and no automatic source deletion.
- [ ] Test self-drop, missing/deleted staged files, Clear/x, captured mouse release and app exit during drag.
- [ ] Check repeated reload/drop/clear for icon, COM, global-memory and HWND handle leaks.

## Native media (v0.3, all still unverified on Windows)

- [ ] Start with no players, then start/pause/stop a supported player; verify the Media tab and collapsed activity update through events.
- [ ] Test at least two providers (e.g. a browser and a desktop music player), switch sources, close the selected player and confirm fallback to the Windows current session.
- [ ] Check supported/unsupported Play/Pause/Previous/Next actions and failure recovery. Actions must retain the foreground editor's focus.
- [ ] Verify metadata/Unicode titles, no art, corrupt/oversized art, and central art cropping. Test rapid track changes while metadata/art requests are outstanding.
- [ ] Compare timeline progress against the actual player after pause/resume, rate changes and seeking. Confirm invalid/live durations do not allow scrub commands.
- [ ] Drag the progress bar beyond its ends, release outside the island, change track/source during a scrub and lose capture; verify no seek goes to a different track.
- [ ] Run Pomodoro and media together. Check bubble alignment, morph, round clipping and click-through gap at multiple DPIs. Click the bubble to open Media and the main pill to open Pomodoro.
- [ ] Confirm the media UI timer stops when collapsed, hidden, paused or on another tab. No waveform/spinning-art/scrolling-title animation is implemented.
- [ ] Quit during manager startup, metadata reads, thumbnail reads and a playback command; verify revoked callbacks, no stale HWND posts and no hung process.
- [ ] Test media access failure and Try again, including STA continuation/message-pump behavior.

## Notifications and MSIX (v0.4, native validation outstanding)

- [x] Run the MSVC build and MakeAppx validation in CI; manifest capabilities/version 0.4.0.0 accepted.
- [ ] Sign with a matching trusted test certificate, install and launch the registered app. Confirm portable mode remains identity-gated.
- [ ] Enable previews, grant/deny/revoke access and restart. The option must start off and retain no text across launches.
- [ ] Deliver real new generic toasts from multiple apps; check source/title/body, 4.5-second expiry, hover pause, removal events and burst limits.
- [ ] Verify no existing Notification Center history is imported and local dismissal does not remove the OS notification.
- [ ] Check foreground focus on ordinary banner arrival and dismissal. Permission/error/tray dialogs are explicit UI exceptions.
- [ ] Test fullscreen hiding, queue resumption, stationary pointer during a morph and notification preemption during media scrubbing.
- [ ] Disable/quit during the permission request or notification bursts. Check revocation, queue clearing, no stale HWND callbacks and no hung process.

## v0.5 notification setup

- Download WinIsland-notification-test; compare certificate thumbprint with Actions summary, review/trust public CER in Local Machine Trusted People, install signed MSIX, quit portable and start installed WinIsland.
- Enable Notification previews, grant access, choose Send test notification. Verify a real Windows notification and island preview appear; then send one from another app.
- If it fails, run notification-diagnostics.ps1 and record package identity/access/stage/HRESULT without notification content. Check Windows Notifications privacy permission and System notification settings/Do not disturb.
- Deny, revoke, re-enable, restart (previews must start off), remove via Notification Center, dismiss locally, hover, fullscreen and quit during permission request. Normal arrivals must not steal focus.
- Remove the exact development certificate from Trusted People after testing; no private key is distributed.
