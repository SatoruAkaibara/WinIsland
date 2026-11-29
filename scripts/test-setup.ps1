param([Parameter(Mandatory=$true)][string]$Setup, [Parameter(Mandatory=$true)][string]$Executable)
$ErrorActionPreference = 'Stop'
if ($env:GITHUB_ACTIONS -ne 'true') { throw 'Installation smoke is restricted to disposable CI runners.' }
$Setup = (Resolve-Path -LiteralPath $Setup).Path
$Executable = (Resolve-Path -LiteralPath $Executable).Path
$install = Join-Path $env:RUNNER_TEMP 'WinIsland-setup-smoke'
$preferences = Join-Path $env:LOCALAPPDATA 'WinIsland'
$shortcut = Join-Path ([Environment]::GetFolderPath('Programs')) 'WinIsland.lnk'
$registry = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\{51385417-6D21-428F-A4D8-E9DFFAA0D9E8}_is1'
if ((Test-Path $install) -or (Test-Path $preferences) -or (Test-Path $registry) -or (Test-Path $shortcut)) {
    throw 'Refusing to modify an existing installation or preferences.'
}
$created = $false
try {
    New-Item -ItemType Directory -Path $preferences | Out-Null
    $created = $true
    $settings = Join-Path $preferences 'settings.ini'
    $pins = Join-Path $preferences 'pins.json'
    '[smoke] preserve=1' | Set-Content $settings
    '{"version":1,"pins":[]}' | Set-Content $pins
    $settingsHash = (Get-FileHash $settings).Hash
    $pinsHash = (Get-FileHash $pins).Hash
    $expected = (Get-FileHash $Executable).Hash
    # Two passes exercise an in-place reinstall using the stable AppId.
    foreach ($pass in 1,2) {
        $process = Start-Process $Setup -ArgumentList @('/VERYSILENT','/SUPPRESSMSGBOXES','/NORESTART',('/DIR="' + $install + '"')) -PassThru
        if (-not $process.WaitForExit(45000)) { $process.Kill(); throw 'Setup timed out.' }
        if ($process.ExitCode -ne 0) { throw "Setup failed: $($process.ExitCode)" }
        if ((Get-FileHash (Join-Path $install 'WinIsland.exe')).Hash -ne $expected) { throw 'Installed EXE mismatch.' }
        if (-not (Test-Path $registry)) { throw 'Per-user uninstall registration missing.' }
        if (-not (Test-Path $shortcut)) { throw 'Start menu shortcut missing.' }
        if ((Get-FileHash $settings).Hash -ne $settingsHash -or (Get-FileHash $pins).Hash -ne $pinsHash) { throw 'Preferences changed.' }
    }
    $report = Join-Path $env:RUNNER_TEMP 'WinIsland-setup-diagnostics.json'
    $app = Start-Process (Join-Path $install 'WinIsland.exe') -ArgumentList ('--diagnose-notifications "' + $report + '"') -PassThru
    if (-not $app.WaitForExit(15000)) { $app.Kill(); throw 'Installed app diagnostics timed out.' }
    if ($app.ExitCode -ne 0) { throw 'Installed app failed to launch.' }
    $state = Get-Content $report -Raw | ConvertFrom-Json
    if ($state.hasPackageIdentity) { throw 'Setup unexpectedly claimed MSIX identity.' }
    $uninstaller = Join-Path $install 'unins000.exe'
    $process = Start-Process $uninstaller -ArgumentList @('/VERYSILENT','/SUPPRESSMSGBOXES','/NORESTART') -PassThru
    if (-not $process.WaitForExit(45000)) { $process.Kill(); throw 'Uninstall timed out.' }
    if ($process.ExitCode -ne 0) { throw "Uninstall failed: $($process.ExitCode)" }
    # Inno's uninstaller uses a child process; observe completion before checking files.
    $deadline = (Get-Date).AddSeconds(15)
    while ((Test-Path (Join-Path $install 'WinIsland.exe')) -and (Get-Date) -lt $deadline) { Start-Sleep -Milliseconds 200 }
    if ((Test-Path (Join-Path $install 'WinIsland.exe')) -or (Test-Path $registry) -or (Test-Path $shortcut)) { throw 'Uninstall left application registration/files.' }
    if ((Get-FileHash $settings).Hash -ne $settingsHash -or (Get-FileHash $pins).Hash -ne $pinsHash) { throw 'Uninstall removed or changed preferences.' }
    Write-Host 'PASS: Setup install/reinstall/launch/uninstall, EXE identity, per-user registration, shortcuts and preference preservation.'
    if ($env:GITHUB_STEP_SUMMARY) { 'Per-user Setup install/reinstall/launch/uninstall and preference preservation: passed. Public Setup is unsigned; no certificate imported.' | Add-Content $env:GITHUB_STEP_SUMMARY }
} finally {
    # This directory was created by this test after the collision checks above.
    if ($created -and (Test-Path $preferences)) { Remove-Item -LiteralPath $preferences -Recurse -Force }
}
