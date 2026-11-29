param([string]$Executable, [string]$Output, [string]$IsccPath)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
if (-not $Executable) { $Executable = Join-Path $root 'build\Release\WinIsland.exe' }
if (-not $Output) { $Output = Join-Path $root 'build-setup' }
$Executable = (Resolve-Path -LiteralPath $Executable).Path
New-Item -ItemType Directory -Force -Path $Output | Out-Null
$Output = (Resolve-Path -LiteralPath $Output).Path
if (-not $IsccPath) {
    $command = Get-Command ISCC.exe -ErrorAction SilentlyContinue
    if ($command) { $IsccPath = $command.Source }
    else { $IsccPath = Join-Path ${env:ProgramFiles(x86)} 'Inno Setup 6\ISCC.exe' }
}
if (-not (Test-Path -LiteralPath $IsccPath -PathType Leaf)) {
    throw 'Install Inno Setup 6 from its official publisher, or pass -IsccPath. No build tool is downloaded automatically.'
}
$project = Get-Content (Join-Path $root 'CMakeLists.txt') -Raw
if ($project -notmatch 'project\(WinIsland VERSION ([0-9.]+)') { throw 'Version missing.' }
$version = $Matches[1]
& $IsccPath "/DAppVersion=$version" "/DAppExe=$Executable" "/DReleaseDir=$Output" (Join-Path $root 'packaging\WinIsland.iss')
if ($LASTEXITCODE -ne 0) { throw 'Inno Setup compilation failed.' }
$setup = Join-Path $Output "WinIsland-$version-Setup-x64.exe"
if (-not (Test-Path -LiteralPath $setup -PathType Leaf)) { throw 'Installer was not produced.' }
Write-Host "Unsigned per-user preview installer: $setup"
