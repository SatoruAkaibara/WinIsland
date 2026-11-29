# Dynamic Island for Windows 11 — Technical & Product Plan

## 1. Executive Summary & Architectural Philosophy

Inspired by Apple's Dynamic Island and high-efficiency native Windows implementations (such as the Windhawk *Dynamic Island for Windows* mod), this project is designed as a **zero-idle-CPU, hardware-accelerated desktop overlay** for Windows 11.

### Core Design Pillars
* **Ultra-Low Memory Footprint:** Target **15–30 MB RAM** (using C++ / Direct2D) or **55–75 MB RAM** (using C# .NET 8 Native AOT + WinUI 3), avoiding heavy Chromium/WebView2 wrappers (`140+ MB`).
* **360Hz+ Fluid Spring Physics:** Hardware-accelerated animations running on the GPU composition thread, scaling seamlessly from `60Hz` laptops to `360Hz+` gaming monitors.
* **Zero Idle CPU Drain:** When settled in the collapsed `Idle` state, the render loop suspends completely (`0%` CPU usage) and wakes exclusively on OS events (media change, clipboard copy, notification arrival, timer tick, or pointer hover).
* **Non-Intrusive Focus Management:** Interacting with controls (pausing music, copying history, adjusting the Pomodoro timer) never steals keyboard focus from your active application or fullscreen game.

---

## 2. Optimal Tech Stack Selection

| Layer | Primary Choice (Maximum Efficiency) | Alternative Choice (Rapid Development) | Purpose |
| :--- | :--- | :--- | :--- |
| **Language & Runtime** | **C++20 (Win32 + C++/WinRT)** | **C# / .NET 8 (Native AOT)** | Native OS bindings with minimal runtime overhead |
| **Rendering & Animation** | **Direct2D + DirectComposition** | **WinUI 3 (`Windows.UI.Composition`)** | GPU-accelerated vector drawing, blur/acrylic, and spring physics |
| **Media Integration** | `GlobalSystemMediaTransportControls` (WinRT) | `GlobalSystemMediaTransportControls` (WinRT) | Universal playback control (Spotify, Chrome, Edge, VLC, Apple Music) |
| **Notifications** | `UserNotificationListener` (WinRT) | `UserNotificationListener` (WinRT) | Real-time Windows 11 toast interception |
| **Clipboard & Windowing** | `user32.dll`, `dwmapi.dll`, `shell32.dll` | Win32 P/Invoke (`CsWin32`) | `WM_CLIPBOARDUPDATE`, `WM_NCHITTEST`, DWM blur, icon extraction |

---

## 3. Core Feature Specifications

### 3.1 Media Player & Audio Visualizer
* **Universal Session Control:** Hooks into Windows' `GlobalSystemMediaTransportControlsSessionManager` to detect active media sessions across browsers and desktop players.
* **Cross-Source Switching:** If multiple apps are playing media simultaneously (e.g., YouTube in Chrome and Spotify), users can toggle between active sources directly inside the expanded card.
* **Dynamic Album-Art Tinting:** Extracts the dominant color from the current track's album art to apply a subtle, living accent wash across the island's background.
* **UI States:**
  * *Collapsed:* `32x32 px` rounded album thumbnail on the left + 4-bar real-time animated audio waveform on the right.
  * *Expanded:* `64x64 px` album art, scrolling marquee title/artist, interactive scrubbable progress bar, and Previous / Play-Pause / Next controls.

### 3.2 Clipboard Manager
* **Event-Driven Hook:** Registers `AddClipboardFormatListener(hwnd)` to react instantaneously to `WM_CLIPBOARDUPDATE` messages without polling.
* **Rolling Ring Buffer:** Stores the last **15 clipboard items** in memory:
  * **Text & Links:** Truncates UI previews to `120` characters; detects hex color codes (e.g., `#1E1E2E`) and renders an inline color swatch.
  * **Images:** Downscales screenshots to `64x64 px` thumbnails (capped at 3 cached images in RAM to prevent memory spikes).
* **1-Click Auto-Paste:** Clicking any history card writes the entry back to the system clipboard, collapses the island, and dispatches `SendInput` (`Ctrl + V`) to the previously active window.
* **Instant Copy Feedback:** Briefly pulses a `"Copied"` pill badge with the source app's `64px` executable icon for `1.2 seconds` whenever `Ctrl + C` is triggered.

### 3.3 Quick Access Apps & File Shelf
* **Pinned App Launcher:** Reads pinned executables, folders, or URLs from `%LocalAppData%\WinIsland\pins.json` and extracts crisp `48x48 px` icons once at startup via `SHGetFileInfo`.
* **Hover Magnification:** Smooth spring-scaled icon magnification on pointer hover (macOS Dock behavior).
* **Drag-and-Drop File Shelf:**
  * Dragging any file from File Explorer onto the island opens the File Shelf tab and parks a lightweight file-path reference (never copies or moves the actual file).
  * Users can switch workspaces/apps and drag files directly out of the island into Discord, email clients, or target folders.

### 3.4 Notification Popups
* **Live Toast Interception:** Subscribes to `UserNotificationListener.NotificationChanged` to capture incoming Windows 11 notifications.
* **Rich App Icon Extraction:** Extracts the originating application's logo (`AppInfo.DisplayInfo.GetLogo()`) alongside the notification title and message body.
* **Smart Auto-Dismiss:** Morphs smoothly into a wide banner (`380 x 76 px`) for `4.5 seconds`, automatically pausing the dismiss timer if the user hovers over the banner.

### 3.5 Adjustable Pomodoro Timer
* **Precision State Machine:** Cycles cleanly through `Focus` $\rightarrow$ `Short Break` $\rightarrow$ `Long Break` with subtle synthesized audio chimes.
* **Effortless Time Adjustment:**
  * **Scroll-Wheel Control:** Scrolling the mouse wheel over the timer digits adjusts duration smoothly in `1-minute` or `5-minute` increments (range: `1m` to `90m`).
  * **Quick Presets & Stepper Buttons:** One-click `15m`, `25m`, and `50m` preset pills plus `-` / `+` buttons.
* **Optional Focus Integration:** Can automatically toggle Windows Focus Assist / Do Not Disturb while a focus session is active.
* **UI States:**
  * *Collapsed:* Minimalist timer icon on the left + tabular monospace `MM:SS` countdown and radial progress ring on the right.
  * *Expanded:* Large radial progress gauge, duration controls, Start/Pause, Reset, and Skip Phase actions.

### 3.6 Optional Desktop Polish Modules
* **Scroll-Wheel Tab Switching:** When expanded, scrolling anywhere on the header smoothly cycles across `Media` $\rightarrow$ `Pomodoro` $\rightarrow$ `Clipboard` $\rightarrow$ `Apps & Shelf`.
* **Hardware Privacy Indicators:** Rate-limited polling of Windows Capability Access Manager registry keys to display a pulsing **green dot** (Camera active) or **orange dot** (Microphone active).
* **Idle Dashboard:** Minimal clock, battery percentage pill, and pagination dots when hovered with no active media or timers.

---

## 4. Motion Physics & Rendering Engine

### 4.1 Damped Harmonic Oscillator (Spring Physics)
Instead of rigid CSS/Bezier curves, all geometry transitions (`Width`, `Height`, `CornerRadius`, `Scale`, and split-bubble `OffsetX`) are governed by a second-order damped spring solver:

$$F = -k(x - x_{\text{target}}) - c \cdot v$$

Where $k$ is spring stiffness, $c$ is damping coefficient, $x$ is current property value, and $v$ is velocity.

| Animation Preset | Stiffness ($k$) | Damping ($c$) | Visual Feel |
| :--- | :--- | :--- | :--- |
| **Smooth** | `240` | `31` | Critically damped; zero overshoot, calm settle |
| **Default (iOS-like)** | `320` | `25` | Slight organic overshoot (`~3%`) on expansion, crisp collapse |
| **Bouncy** | `380` | `20` | Playful elastic expansion for tactile interactions |
| **Snappy** | `480` | `36` | Ultra-fast response tuned for `240Hz–360Hz` displays |

### 4.2 Split "Live Activities" Mode
When **both** the Media Player and Pomodoro Timer are active simultaneously:
1. The main pill houses the **Pomodoro Timer** (`220 x 36 px`).
2. A detached circular **Secondary Bubble** (`36 x 36 px`) springs out `8 px` to the right displaying the spinning album art.
3. Hovering either surface merges them seamlessly into the unified expanded container.

---

## 5. Windowing, Visual Materials & Memory Budget

### 5.1 Flicker-Free Win32 Host Architecture
* **Fixed Maximum Host Window:** Create a single borderless, transparent top-most window sized to the maximum expanded canvas (`460 x 190 px`), anchored top-center (`X = (MonitorWidth - 460) / 2`, `Y = 8`).
* **Click-Through Hit Testing (`WM_NCHITTEST`):** Intercept `WM_NCHITTEST` in the window procedure:
  * If cursor `(x, y)` lies **outside** the pill's current animated bounding box, return `HTNOWHERE` (`0`) so clicks pass directly through to underlying windows.
  * If cursor `(x, y)` lies **inside** the pill, return `HTCLIENT` (`1`).
* **Extended Window Styles:** Combine `WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TOPMOST` so the island never appears in `Alt+Tab`, never steals focus, and renders with per-pixel alpha.
* **Fullscreen Auto-Hide:** Poll `SHQueryUserNotificationState` every `1.5 seconds` (or subscribe to foreground window rect hooks) to slide the island smoothly off the top edge when a fullscreen game or video player is active.

### 5.2 Visual Materials & Customization
* **Shapes:** `Pill` (floating rounded capsule), `Notch` (flush with top screen edge, flat top corners), and `Windows 11` (`8px` rounded rectangle matching native flyouts).
* **Backdrop Materials:** Genuine Windows DWM Blur / Frosted Acrylic (`DwmSetWindowAttribute`), plus `#RRGGBBAA` alpha-channel hex tinting.
* **Curated Themes:** `Obsidian` (`#0A0A0A`), `Graphite` (`#18181B`), `Slate` (`#1E293B`), `Nord` (`#2E3440`), and light `Porcelain` (`#F8FAFC`).
* **Multi-Monitor Positioning:** Pin to Primary Monitor, Specific Monitor Index, or **Follow Mouse** mode (moves smoothly to whichever monitor the cursor enters).

### 5.3 Strict Memory Budget

| Subsystem | Allocation Strategy | Max RAM Budget |
| :--- | :--- | :--- |
| **Direct2D / SwapChain** | Single `DXGI_SWAP_CHAIN_DESC1` sized `460x190` | `~6.0 MB` |
| **Album Art Cache** | Downscale to `96x96` on decode; dispose prior track immediately | `~0.2 MB` |
| **Clipboard Buffer** | Max 15 text items (`<= 4 KB` each) + max 3 thumbnails (`64x64`) | `~0.5 MB` |
| **App Icon Atlas** | Extract `48x48` icons once on load into pooled texture atlas | `~1.5 MB` |
| **Core Runtime & Hooks** | Win32 message loop, WinRT sessions, JSON config | `~12.0 MB` |
| **Total Target Footprint** | **Steady-State Idle & Active** | **`~20–28 MB`** |

---

## 6. State & Priority Arbitration Matrix

When multiple events occur simultaneously, the **State Arbiter** resolves layout priority deterministically:

| Priority | State | Trigger Event | Target Dimensions | Auto-Collapse Rule |
| :--- | :--- | :--- | :--- | :--- |
| **1 (Highest)** | `NotificationBanner` | Incoming Windows Toast | `380 x 76 px` | `4.5s` timer (pauses on hover) |
| **2** | `ClipboardPulse` | `WM_CLIPBOARDUPDATE` | `210 x 36 px` | `1.2s` flash, reverts to prior state |
| **3** | `UserExpanded` | Hover (`300ms` delay) or Click | `440 x 175 px` | Collapses `450ms` after pointer exit |
| **4** | `DualLiveActivity` | Media Playing + Pomodoro Running | `220 x 36 px` + `36x36` bubble | Persists until one activity stops |
| **5** | `SingleLiveActivity` | Media Playing **or** Pomodoro Running | `210 x 36 px` | Persists until activity stops |
| **6 (Lowest)** | `Idle` | No active alerts or sessions | `126 x 32 px` | Default resting state |

---

## 7. Project Directory Structure & Implementation Roadmap

```text
WinIsland/
├── CMakeLists.txt                  # C++20 / WinRT / Direct2D / DirectComposition build
├── appxmanifest.xml                # Package identity for UserNotificationListener
├── assets/
│   └── chimes/                     # Lightweight PCM chimes for Pomodoro transitions
├── src/
│   ├── main.cpp                    # Single-instance mutex, Tray icon, Win32 message loop
│   ├── core/
│   │   ├── IslandWindow.hpp/.cpp   # HWND creation, WS_EX_NOACTIVATE, WM_NCHITTEST passthrough
│   │   ├── RenderEngine.hpp/.cpp   # Direct2D device context, DWM blur, 360Hz frame pacer
│   │   ├── SpringSolver.hpp/.cpp   # Damped harmonic oscillator & preset curves
│   │   └── StateArbiter.hpp/.cpp   # 6-tier priority queue & split-bubble layout math
│   ├── modules/
│   │   ├── MediaModule.hpp/.cpp    # GSMTC session listener, waveform FFT/bars, color extractor
│   │   ├── ClipboardModule.hpp/.cpp# WM_CLIPBOARDUPDATE ring buffer & SendInput paste
│   │   ├── QuickAppsModule.hpp/.cpp# JSON pinned apps, SHGetFileInfo icons, drag-drop file shelf
│   │   ├── NotifyModule.hpp/.cpp   # UserNotificationListener queue & app logo decoding
│   │   └── PomodoroModule.hpp/.cpp # Scroll-adjustable timer, presets, Focus Assist toggle
│   └── ui/
│       ├── ThemeManager.hpp/.cpp   # Obsidian/Graphite/Nord/Porcelain palettes & accent tinting
│       └── TrayMenu.hpp/.cpp       # System tray & right-click context menu
└── tests/
    └── SpringSolverTests.cpp       # Unit tests verifying damping convergence & zero-CPU sleep
```

### 4-Sprint Implementation Roadmap
1. **Sprint 1 — Window Shell, Direct2D Renderer & Spring Physics:**
   * Implement `IslandWindow` (`WS_EX_NOACTIVATE`, `WS_EX_TOOLWINDOW`, `WM_NCHITTEST`), `RenderEngine` with DWM Acrylic backdrop, and `SpringSolver`. Verify `0%` idle CPU usage and `120Hz+` hover-expand transitions.
2. **Sprint 2 — Pomodoro Timer & Quick Access / File Shelf:**
   * Build the expanded tab header with scroll-wheel navigation, implement `PomodoroModule` (scroll-wheel time adjustment + presets), and build `QuickAppsModule` with JSON persistence and `OLE` drag-and-drop file staging.
3. **Sprint 3 — Media Player & Clipboard Manager:**
   * Connect `GlobalSystemMediaTransportControls` for live playback, album-art color tinting, and split-bubble Live Activities. Hook `WM_CLIPBOARDUPDATE` for instant copy pulses and 1-click auto-paste history.
4. **Sprint 4 — Notifications, Fullscreen Auto-Hide & Profiling:**
   * Integrate `UserNotificationListener`, add `SHQueryUserNotificationState` fullscreen auto-hide, implement hardware privacy indicator dots, and profile steady-state RAM under `30 MB`.