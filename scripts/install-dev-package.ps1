param([string]$Package)
$ErrorActionPreference = "Stop"
if (-not $Package) {
    $packages = @(Get-ChildItem -LiteralPath $PSScriptRoot -Filter "WinIsland_*_x64.msix" -File)
    if ($packages.Count -ne 1) { throw "Expected one MSIX beside this script, or pass -Package." }
    $Package = $packages[0].FullName
}
$signature = Get-AuthenticodeSignature -LiteralPath $Package
if ($signature.Status -ne "Valid") {
    throw "Package signature is not trusted/valid ($($signature.Status)). Review INSTALL.md and the public certificate first."
}
if ($signature.SignerCertificate.Subject -ne "CN=WinIslandDev") { throw "Unexpected development publisher." }
if (Get-Process -Name WinIsland -ErrorAction SilentlyContinue) { throw "Quit WinIsland from its tray menu first." }
Add-AppxPackage -Path (Resolve-Path -LiteralPath $Package).Path
Write-Host "Installed. Start WinIsland from the Start menu, then enable Notification previews in its tray menu."
