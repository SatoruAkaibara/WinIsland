#!/usr/bin/env sh
# Optional Linux -> Windows x64 build with Zig 0.17.1. Runtime source dependencies are unchanged.
set -eu
if [ "$#" -gt 0 ]; then task_zig="$1"; else task_zig="${ZIG:-zig}"; fi
case "$task_zig" in /*) ;; */*) task_zig="$(cd "$(dirname "$task_zig")" && pwd)/$(basename "$task_zig")";; esac
cd "$(dirname "$0")/.."
mkdir -p build-cross
"$task_zig" rc /d WINISLAND_EMBED_MANIFEST /fo build-cross/WinIsland.obj src/platform/WinIsland.rc
"$task_zig" c++ -target x86_64-windows-gnu -std=c++20 -O2 -s -fms-extensions \
  -Wall -Wextra -Werror -Wno-missing-field-initializers \
  -DUNICODE -D_UNICODE -DWIN32_LEAN_AND_MEAN -DWINRT_LEAN_AND_MEAN -DNOMINMAX -DWINVER=0x0A00 \
  -Isrc -isystem third_party/cppwinrt src/main.cpp src/platform/IslandWindow.cpp src/platform/RenderEngine.cpp src/platform/SettingsWindow.cpp \
  src/platform/ClipboardService.cpp src/platform/QuickAppsService.cpp src/platform/FileDropService.cpp src/platform/MediaService.cpp src/platform/NotificationService.cpp src/platform/AudioPeakService.cpp \
  build-cross/WinIsland.obj -ld3d11 -ldxgi -ld2d1 -ldwrite -ldcomp -ldwmapi \
  -luser32 -lgdi32 -lshell32 -lole32 -loleaut32 -luuid -lwindowscodecs -ladvapi32 \
  -lapi-ms-win-core-winrt-l1-1-0 -lapi-ms-win-core-winrt-string-l1-1-0 \
  -lapi-ms-win-core-winrt-error-l1-1-0 -lapi-ms-win-core-winrt-error-l1-1-1 \
  -lapi-ms-win-core-winrt-roparameterizediid-l1-1-0 -lapi-ms-win-core-com-l1-1-1 \
  -municode -Wl,--subsystem,windows -o build-cross/WinIsland.exe
if [ -d assets/fonts ]; then mkdir -p build-cross/assets; cp -R assets/fonts build-cross/assets/; fi
printf 'Built: %s/build-cross/WinIsland.exe\n' "$PWD"
