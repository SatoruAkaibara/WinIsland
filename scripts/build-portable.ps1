param([Parameter(Mandatory=$true)][string]$Zig)
$ErrorActionPreference='Stop'
$Zig=(Resolve-Path -LiteralPath $Zig).Path
Push-Location (Join-Path $PSScriptRoot '..')
try {
    New-Item -ItemType Directory -Path build-portable -Force | Out-Null
    if (-not $env:ZIG_GLOBAL_CACHE_DIR) { $env:ZIG_GLOBAL_CACHE_DIR=Join-Path (Get-Location) 'build-portable\zig-cache' }
    & $Zig rc /d WINISLAND_EMBED_MANIFEST /fo build-portable/WinIsland.obj src/platform/WinIsland.rc
    if($LASTEXITCODE) { throw 'Resource compilation failed' }
    $buildArgs=@('c++','-target','x86_64-windows-gnu','-std=c++20','-O2','-s','-fms-extensions',
        '-Wall','-Wextra','-Werror','-Wno-missing-field-initializers',
        '-DUNICODE','-D_UNICODE','-DWIN32_LEAN_AND_MEAN','-DWINRT_LEAN_AND_MEAN','-DNOMINMAX','-DWINVER=0x0A00',
        '-Isrc','-isystem','third_party/cppwinrt',
        'src/main.cpp','src/platform/IslandWindow.cpp','src/platform/RenderEngine.cpp','src/platform/SettingsWindow.cpp',
        'src/platform/ClipboardService.cpp','src/platform/QuickAppsService.cpp','src/platform/FileDropService.cpp',
        'src/platform/MediaService.cpp','src/platform/NotificationService.cpp','src/platform/AudioPeakService.cpp',
        'build-portable/WinIsland.obj','-ld3d11','-ldxgi','-ld2d1','-ldwrite','-ldcomp','-ldwmapi',
        '-luser32','-lgdi32','-lshell32','-lole32','-loleaut32','-luuid','-lwindowscodecs','-ladvapi32',
        '-lapi-ms-win-core-winrt-l1-1-0','-lapi-ms-win-core-winrt-string-l1-1-0',
        '-lapi-ms-win-core-winrt-error-l1-1-0','-lapi-ms-win-core-winrt-error-l1-1-1',
        '-lapi-ms-win-core-winrt-roparameterizediid-l1-1-0','-lapi-ms-win-core-com-l1-1-1',
        '-municode','-Wl,--subsystem,windows','-o','build-portable/WinIsland.exe')
    & $Zig @buildArgs
    if($LASTEXITCODE) { throw 'App compilation failed' }
    if(Test-Path -LiteralPath 'assets/fonts') {
        New-Item -ItemType Directory -Path 'build-portable/assets' -Force | Out-Null
        Copy-Item -LiteralPath 'assets/fonts' -Destination 'build-portable/assets' -Recurse -Force
    }
    foreach($suite in @('Core','Feature','Media','Notification','Activity','Navigation')) {
        & $Zig c++ -std=c++20 -O2 -Wall -Wextra -Werror -Isrc "tests/${suite}Tests.cpp" -o "build-portable/${suite}Tests.exe"
        if($LASTEXITCODE) { throw "$suite compilation failed" }
        & ".\build-portable\${suite}Tests.exe"
        if($LASTEXITCODE) { throw "$suite tests failed" }
    }
    & $Zig c++ -std=c++20 -O2 -Wall -Wextra -Werror -Wno-missing-field-initializers -fms-extensions -DUNICODE -D_UNICODE -DWIN32_LEAN_AND_MEAN -DNOMINMAX -Isrc tests/SettingsTests.cpp -luser32 -ladvapi32 -ldwrite -o build-portable/SettingsTests.exe
    if($LASTEXITCODE) { throw 'Settings compilation failed' }
    & '.\build-portable\SettingsTests.exe'
    if($LASTEXITCODE) { throw 'Settings tests failed' }
    Write-Output 'Built and tested: build-portable/WinIsland.exe'
} finally { Pop-Location }
