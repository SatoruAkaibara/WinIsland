# WinIsland 0.8.0 — smart navigation preview

WinIsland 0.8.0 public preview. Runtime behavior is described below; public installation instructions are in INSTALL.md.

## Behavior

The fixed tab header remains available while four independent panels retarget from their currently sampled opacity/position. Entrance is 250 ms cubic ease-out from an 8-DIP upward offset, outgoing fade 120 ms. Selection changes immediately; outgoing controls have no hit areas and incoming body actions wait until entrance completion. Clipboard page, Apps subsection/pages and the timer are retained across navigation. Media events do not select a feature.

Wheel down/up advances/reverses Media, Pomodoro, Clipboard, Apps with wrapping. Partial steps accumulate to 120, clear on direction/routing changes or 400 ms idle, and never spill past pageable Clipboard/Pins/Shelf boundaries. Wheel duration editing is removed. Busy scrubbing/file-drag and notification/status/clipboard-feedback views suppress feature navigation.

Idle visibility has separate hidden, revealing, visible, hiding and fullscreen-suppressed states. The persisted Hide when idle preference defaults on. Any tracked playing session, timer, notification or temporary feedback counts as activity; paused sources and stored items do not. Pointer/capture/menu/drag interactions hold visibility. Idle leave holds 600 ms then contracts/fades for 180 ms. Reduced motion retains deadlines and snaps the final visual. Hidden rendering excludes DXGI pacing and stops the audio meter.

A native topmost, non-activating 160 x 8-DIP sensor receives mouse/drag messages at the selected monitor top edge. Continuous hover arms a 120 ms one-shot reveal, followed by compact reveal and the existing expansion delay. A temporary native corridor bridges the gap to the pill. Click/wheel opens immediately and restores the last feature; dragging reveals Apps/Shelf. Fullscreen suppresses both HWNDs and re-evaluates activity on exit. Sensor reconfiguration is cached to avoid idle window-message churn. The sensor uses one-alpha layered hit testing because a zero-alpha native layered window passes mouse input through.

Eight Windows media sessions have playback subscriptions; only the selected source has metadata/timeline/art requests. Selection prefers a playing Windows current source, then the selected playing source, then the latest observed playback start. Initial discovery does not invent starts. Manual overrides expire on another source starting, selected-source removal, or its pause/stop while another plays. Status changes are sampled together on the UI thread. Binding/revision guards reject stale metadata/art/scrubs; command serials prevent a canceled old command from blocking/clearing a new source command. Source text/art crossfades for 200 ms with at most incoming/outgoing decoded resources and existing image limits. Incoming controls/timeline never use outgoing state.

## Verification status

Portable model suites pass, including navigation interruptions, accumulation/routing/wrapping/boundaries, visibility deadlines/preemption/reduced motion, and media-selection precedence/manual/removal/paused/simultaneous scenarios. Synthetic monitor geometry covers 800, 1280, 1920, 2560, 3440 and 3840 widths at 100/125/150/200% and negative coordinates. These are mathematical checks, not physical display observations.

Native CI includes a real HWND sensor region/style test over the synthetic monitor/DPI matrix and --verify-ui automated navigation/input/idle-frame/fullscreen-state checks with GPU PNG captures. The pointer and fullscreen inputs in that smoke test are controlled; it does not establish real interactive hit testing, foreground fullscreen detection or media-provider behavior. The production rendering path can fall back to native D3D11 WARP when hardware creation fails; no performance target is claimed for either path.

The v0.8 runtime passed native MSVC, eight Windows suites, six Linux suites, native GPU smoke/idle-reveal checks, diagnostics, MakeAppx and developer MSIX install/identity on hosted runners. Physical pointer/drag, two real providers and actual monitor/DPI changes remain pending. See BUILD_VERIFICATION.md.

## Preview and installation

Use public Setup or the portable ZIP as described in INSTALL.md. Developers can run WinIsland.exe --inspect for a separate preview; it shares UI preferences and has an independent timer. The public downloads are unsigned and do not provide MSIX notification previews. Development signing/trust is a separate testing workflow, not a public installation requirement.

Native wake recovery replaces the small composition swap surface/latency handle on reveal while retaining the graphics device/fonts/artwork/icons. Generation checks prevent stale pacing results. No Present is queued while hidden. Canceled media provider commands have a two-operation total bound, including obsolete canceled work.
