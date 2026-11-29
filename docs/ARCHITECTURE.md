# 0.8.0 final verification and wake recovery

The final source passed native/UI/package CI (see BUILD_VERIFICATION.md). Hidden composition surfaces can retain an unconsumed Present or an obsolete pacing signal; reveal recreates only the swap surface/latency handle, rebinds the existing D2D context/DirectComposition visual and increments the resource generation. Device, fonts, artwork and icon caches survive. The main loop submits no frames after visibility becomes hidden. Native smoke captures verify resumed rendering after an idle hide.

Canceled provider commands use source/serial guards and a maximum of two outstanding operations including obsolete canceled work. A stalled provider can temporarily gate new commands without retaining an unbounded coroutine queue. All playback subscriptions publish coalesced bits; UI-thread batching chooses the source. See SMART_NAVIGATION.md and HANDOFF.md for current observed versus pending interactive checks.

---

# 0.8.0 navigation, visibility and media policy

Navigation.hpp contains interruptible per-panel cubic tweens and wheel routing/accumulation. Visibility.hpp separates idle suppression from fullscreen and owns monotonic opacity/idle deadlines. HoverSensor is a native non-activating HWND with a bounded region and temporary corridor; mouse messages/one-shot timers drive reveal, with cached reconfiguration to preserve idle suspension. Feature state stays in the existing host/module models.

MediaSelection.hpp owns the bounded automatic/manual precedence policy. All tracked sessions publish coalesced playback signals; UI-thread reconciliation applies one status batch. Metadata/art subscriptions remain selected-source-only. Binding/revision checks and command serials invalidate old work; renderer caches at most incoming/outgoing artwork for the 200 ms source fade. No foreground guessing, audio recording or media-status polling is added. Native UI smoke tests capture the real rendering path with synthetic HWND inputs; real providers/physical hover and DPI traversal require a separate interactive Windows run.

---

# v0.7 Apple reference additions

FontLoader delegates to a shared FontCatalog owning system/custom DirectWrite collections and loader registration lifetime. App-local font discovery is capped at 16 files, 16 MiB/file and 64 MiB total; no GDI registration, global font installation or font downloads. Both graphics surfaces pass the selected collection to CreateTextFormat. tnum is applied through IDWriteTypography.

ActivityPresentation contains tested main/satellite routing, a single scrubber geometry and startup-suppressed status pulse state. Clipboard preempts notifications; notifications preempt system feedback; media owns persistent main presentation. Power broadcasts and endpoint volume notifications feed short actual-status pulses. There is no continuous power polling. Endpoint callbacks close before HWND teardown.

The clean media card retains a small labeled tab strip and honest session cycling, not an OS audio-output picker. Notification green actions activate the AppInfo identity via IApplicationActivationManager; they do not accept arbitrary commands or interpret toast text as URLs. Source initials remain the fallback avatar. The optional font and notification changes preserve all previous bounds, notification opt-in and no-persistence behavior.

---

# v0.6 UI and Settings additions

AudioPeakService samples the default multimedia render endpoint at 33 ms while playing media is visible and reduced motion is off; no PCM/microphone capture or recording. Endpoint callbacks rebind safely; unavailable endpoints retry at most once per two seconds. Six weighted bars share the real measured envelope. ui/LiveActivity.hpp owns silence settling, marquee timing and hex-color parsing. RenderEngine caches bounded text layouts, applies real gradient opacity masks and clips content to the rounded shell. Shell springs and content opacity/scale animate separately.

SettingsStore persists bounded UI preferences to the existing INI and notifies the host. SettingsPanel uses reusable native controls; SettingsWindow owns a separate Direct2D/DirectComposition graph whose frame handle participates in the same message wait. No browser runtime or fixed render loop was added. Settings model/input tests are Windows-only. Notification test/diagnostic/packaging behavior from main is preserved. The optional --inspect QA mode has its own mutex/location and intentionally bypasses fullscreen hiding.

---

## Historical v0.5 baseline

# Architecture and implementation decisions

## Current boundaries

`src/core` and `src/modules` are platform-independent C++20 models. The native MediaService now uses a bundled, licensed C++/WinRT projection for GSMTC and stream APIs. They accept elapsed or absolute monotonic time from their caller. `src/platform` owns Win32 resources, graphics and clipboard integration. The UI thread owns all state; there are no background polling workers. GPU rendering is used, but spring calculations and draw submission currently run on the application UI thread, not entirely on the compositor thread.

The host was cross-compiled for Windows x64 using Zig 0.17.1/Clang with MinGW headers. It has not been run on Windows. Native MSVC/CMake, Windows tests and unsigned MSIX packaging subsequently passed GitHub Actions; interactive Windows testing remains outstanding.

The renderer uses a hardware D3D11 device with BGRA support, a two-buffer premultiplied-alpha composition swap chain, a Direct2D target and a DirectComposition visual attached to the HWND. Font formats and the drawing brush are reused. A detected removed/reset graphics device triggers graph recreation; the implementation still needs real device-loss testing.

## Decisions that amend the original plan

| Topic | Current implementation and reason |
| --- | --- |
| Click-through | `HTNOWHERE` does not promise arbitrary cross-process passthrough. `HTTRANSPARENT` is documented in terms of windows in the same thread. The host instead applies a rounded `SetWindowRgn` that follows the animated surface, removing the surrounding canvas from the window shape. Validate against independent apps on Windows, including rounded corners. |
| Host style | `WS_EX_NOREDIRECTIONBITMAP`, `WS_EX_TOOLWINDOW`, `WS_EX_NOACTIVATE` and topmost positioning. The host is not an `UpdateLayeredWindow` CPU bitmap surface. Its visual transparency comes from DirectComposition. |
| Canvas size | 480 × 200 device-independent units, allowing spring overshoot around a 440 × 175 expanded surface. Raster dimensions scale with DPI. Geometry is capped to the host bounds. |
| Frame pacing | A `DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT` composition swap chain, plus `MsgWaitForMultipleObjectsEx` for messages. No fixed 360 Hz timer. Wait on DXGI before drawing, including the first frame. Stop including that handle in the wait set once there is no animation or invalidated content. |
| Idle versus active | Fully idle rendering blocks on messages. An active Pomodoro uses a 200 ms Windows timer and redraws on displayed-second changes. A playing, valid media timeline redraws once per second only while its expanded Media tab is visible; it extrapolates the last sample instead of polling GSMTC. Clipboard capture retries only a busy OpenClipboard result, at most three times at 40 ms intervals; hover and pulse timers are one-shot. OS events can still wake the process. Literal 0% CPU has not been measured. |
| Spring solver | Analytical unit-mass solution for underdamped, critical and overdamped cases. Preserves velocity on retarget; snaps only near rest. The plan's preset labels/overshoot percentages are aesthetic estimates, not verified percentages. |
| Acrylic | Not implemented. Current themes use solid fills. A DWM attribute call alone is not assumed to provide a usable, correctly clipped acrylic backdrop for this composition host. Investigate supported materials after native validation. |
| Clipboard | Opt-in text history, in memory only. Bound scans and allocations; skip oversized text rather than silently changing the content returned by a later copy. Images, source icons, color swatches and auto-paste remain pending. Clipboard events indicate content updates, not proof that Ctrl+C was pressed. |
| Fullscreen detection | Foreground and foreground-location WinEvent hooks rather than a 1.5-second polling timer. Exact full-monitor windows hide the island on the same monitor. Exclusive fullscreen, shell transitions and presentation modes still need verification. |
| Pomodoro | Monotonic absolute deadlines; completion checked independently of draw cadence. Next phases wait for manual Start. Only completed focus sessions count toward the fourth-session long break. Skips do not count. Restart does not restore the timer. |
| Configuration | Small INI for preferences and a strict bounded UTF-8 `pins.json` schema. Twelve pins maximum; file paths or http/https targets only. Invalid reloads preserve the previous model. No external JSON runtime/parser dependency. |
| Notifications | Opt-in UserNotificationListener, bounded in-memory event and preview queues, hover/fullscreen-paused expiry, removal handling. Requires real package identity and permission; portable mode is gated. Signed MSIX installation and package identity passed CI; interactive Windows 11 access/delivery remains untested. |
| Media waveform | GSMTC playback metadata is not PCM audio. A true real-time waveform/FFT would require an audio source such as WASAPI loopback; do not label decorative bars as measured audio. |
| Privacy indicators | Deferred. Capability Access Manager registry polling is not assumed to be a reliable, documented real-time privacy API. |
| Performance targets | 15–30 MB, 120–360+ Hz and zero-idle-CPU remain goals. Measure private bytes, working set, GPU allocation and CPU separately. No metrics have been measured for the Windows host. |

## Primary references consulted

The following are API references for decisions, not evidence that the Windows host has passed tests:

- [WM_NCHITTEST return-value semantics](https://learn.microsoft.com/en-us/windows/win32/inputdev/wm-nchittest)
- [SetWindowRgn and region ownership](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setwindowrgn)
- [Composition target clipping and lifetime](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositiondevice-createtargetforhwnd)
- [Composition swap-chain requirements](https://learn.microsoft.com/en-us/windows/win32/api/dxgi1_2/nf-dxgi1_2-idxgifactory2-createswapchainforcomposition)
- [DXGI frame-latency wait handle and CloseHandle](https://learn.microsoft.com/en-us/windows/win32/api/dxgi1_3/nf-dxgi1_3-idxgiswapchain2-getframelatencywaitableobject)
- [System backdrop types and minimum Windows builds](https://learn.microsoft.com/en-us/windows/win32/api/dwmapi/ne-dwmapi-dwm_systembackdrop_type)
- [Notification listener capabilities and permission](https://learn.microsoft.com/en-us/windows/uwp/design/shell/tiles-and-notifications/notification-listener)

## Pins and shelf implementation

`Pins.hpp` implements the bounded version-1 JSON schema; `Text.hpp` validates Unicode and absolute paths. `QuickAppsService` loads, atomically saves and launches pins, and owns extracted HICON handles. `RenderEngine` owns bounded WIC-to-Direct2D icon copies and clears them on reload/device recreation. A spring per pin handles magnification and stops at rest.

`FileShelf.hpp` stores up to eight paths and parses/serializes little-endian Unicode DROPFILES without unchecked struct casts or unbounded string scans. Batch validation commits atomically. `FileDropService` implements IDropTarget, IDataObject and IDropSource; COM entry points catch C++ exceptions. OleInitialize replaces bare CoInitializeEx because OLE drag/drop requires it. Incoming and outgoing transfers advertise COPY only. RevokeDragDrop and release occur before destroying the host. Staging never copies or deletes file bytes.

Render resource generations prevent an old signaled swap-chain handle from causing an unpaced first draw after DPI/device graph recreation. Rounded OS regions are updated only when their pixel geometry changes. Native runtime behavior remains unverified.

## Extension order

First run and smoke-test the app on an interactive Windows desktop; the MSVC build and tests already passed CI. Then separate view drawing from `IslandWindow` further and validate the implemented C++/WinRT media service against real players. Preserve event revocation and UI-thread publication; never mutate UI state from event threads.

Next implement notification packaging/permissions and richer clipboard formats after Windows validation. The split bubble is now driven by actual selected media playback plus the running timer. Its OS region is unioned with the pill and leaves the animated gap outside both; portable geometry tests exercise the full spring morph at 30–360 Hz. Keep memory bounds explicit for every decoded image/icon.

Additional references: [OLE drag/drop initialization](https://learn.microsoft.com/en-us/windows/win32/shell/dragdrop), [RegisterDragDrop](https://learn.microsoft.com/en-us/windows/win32/api/ole2/nf-ole2-registerdragdrop), [DoDragDrop](https://learn.microsoft.com/en-us/windows/win32/api/ole2/nf-ole2-dodragdrop), and [SHGetFileInfo icon ownership](https://learn.microsoft.com/en-us/windows/win32/api/shellapi/nf-shellapi-shgetfileinfow).

## Native media service (v0.3)

MediaService calls GlobalSystemMediaTransportControlsSessionManager::RequestAsync, follows the Windows current session until a user cycles sources, keeps at most eight sessions, and subscribes to manager/session changes. Event delegates hold weak references and post coalesced bits through a mutex-protected HWND signal. They do not mutate UI state from event threads. C++/WinRT awaits preserve the originating UI apartment; asynchronous jobs retain only their service implementation and check shutdown/binding/request versions before publication. The signal closes before the window can be destroyed.

There is one metadata job plus one coalesced latest request, one art job plus its latest pending reference, and one control command in flight. Source/track changes invalidate stale results. Shutdown revokes handlers and cancels operations. No player polling, network request, media logging, audio capture or SendInput is used. Runtime cancellation and apartment behavior still need Windows tests.

Timeline Position is current as of LastUpdatedTime, not necessarily as of the getter call. The service corrects plausible UTC sample age (0–24 hours), stores a steady-clock observation and extrapolates only while playing, using the provider's playback rate. Unknown/invalid durations disable seeking. Scrubbing clamps to provider MinSeekTime/MaxSeekTime and int64 tick bounds. The UI sends one command on release and cancels on source/track revision changes.

Art is limited to 1 MiB encoded, decoded dimensions at most 1024 × 1024, and a 96 × 96 cached PBGRA bitmap. WIC crops centrally before scaling; a quantized color mode supplies the tint. Larger/invalid/missing art falls back to a music tile. Decoding currently happens on the UI thread once per art revision and must be profiled. These bounds are not a measured total memory budget.

The Win32 host initializes both OLE and the Windows Runtime as an STA. MSVC uses runtimeobject.lib; cross-builds use the equivalent Windows API-set import libraries supplied by Zig. Generated headers are bundled with MIT notices and exact input provenance. They are not a web runtime and no extra DLL is distributed.

References: [GSMTC manager](https://learn.microsoft.com/en-us/uwp/api/windows.media.control.globalsystemmediatransportcontrolssessionmanager), [timeline Position semantics](https://learn.microsoft.com/en-us/uwp/api/windows.media.control.globalsystemmediatransportcontrolssessiontimelineproperties.position), and [C++/WinRT concurrency](https://learn.microsoft.com/en-us/windows/apps/develop/cpp-winrt/concurrency-2).

## Notification previews (v0.4)

NotificationService checks package identity before requesting access. It remains off until the user enables it from the tray; RequestAccessAsync starts on the UI thread. A weak event delegate sends up to 32 coalesced IDs through a mutex-protected HWND signal. The UI checks access before GetNotification, reads bounded generic-toast text and stores at most eight notices in NotificationQueue. No history enumeration, OS notification deletion or network/disk persistence is used.

The portable model consumes only visible, unhovered time. Hidden/fullscreen or hovered banners pause their 4.5-second budget. At most one native expiry timer is armed. Actual cursor geometry is checked during morphs so a stale hover flag cannot leave a banner stuck. Expiry can retarget back to the activity/idle state; notification preemption cancels an in-progress media scrub.

The package manifest declares userNotificationListener, globalMediaControl and runFullTrust for a packagedClassicApp desktop process. The Windows-only build-msix.ps1 stages assets and invokes MakeAppx, optionally signing with an existing certificate whose subject matches the publisher. It does not create/trust certificates or install anything. XML/capability and PNG checks passed locally, and MakeAppx validation/unsigned package creation passed CI. At v0.4 signing/installation/permission UI were not executed. The v0.5 signing/install/identity smoke now passes CI; interactive permission/delivery remains outstanding. The current source tile is an initial, not an extracted app logo.

## Notification installation and diagnostics (v0.5)

The notification test action creates a silent ToastGeneric through Windows ToastNotificationManager and does not alter the preview queue. This exercises the existing listener path when permission is granted. Failure messages include the stage and HRESULT.

Headless diagnostics run before the single-instance mutex/graphics initialization, initialize a Windows Runtime STA, and query only package identity and current access state. The helper uses Invoke-CommandInDesktopPackage so a running portable copy cannot mask the installed package result. JSON contains no notification content.

The notification-package CI job consumes the native executable, creates a short-lived non-exportable code-signing key, signs the MSIX and exports only the public certificate. Installation/identity smoke testing temporarily trusts that certificate on a disposable Server 2025 runner, then removes its app and trust. Trust on a user's PC is a separate explicit manual step; the installer only validates the signature and calls Add-AppxPackage. Full Windows 11 permission/delivery testing remains required.
