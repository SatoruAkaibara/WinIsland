param(
    [string]$Executable,
    [string]$Publisher = "CN=WinIslandDev",
    [string]$CertificateThumbprint,
    [string]$MakeAppxPath,
    [string]$SignToolPath
)
$ErrorActionPreference = "Stop"
$projectRoot = Split-Path $PSScriptRoot -Parent
if (-not $Executable) { $Executable = Join-Path $projectRoot "build\Release\WinIsland.exe" }
if (-not (Test-Path -LiteralPath $Executable -PathType Leaf)) { throw "Build the Windows executable first, or pass -Executable." }

function Find-SdkTool([string]$ExplicitPath, [string]$Name) {
    if ($ExplicitPath) {
        if (-not (Test-Path -LiteralPath $ExplicitPath -PathType Leaf)) { throw "Tool not found: $ExplicitPath" }
        return (Resolve-Path -LiteralPath $ExplicitPath).Path
    }
    $command = Get-Command $Name -ErrorAction SilentlyContinue
    if ($command) { return $command.Source }
    $sdkBin = Join-Path ${env:ProgramFiles(x86)} "Windows Kits\10\bin"
    $candidate = Get-ChildItem -Path $sdkBin -Directory -ErrorAction SilentlyContinue |
        Where-Object { $_.Name -match '^10\.0\.[0-9]+\.[0-9]+$' } |
        Sort-Object { [version]$_.Name } -Descending |
        ForEach-Object { Join-Path $_.FullName "x64\$Name" } |
        Where-Object { Test-Path -LiteralPath $_ -PathType Leaf } | Select-Object -First 1
    if (-not $candidate) { throw "$Name was not found. Install the Windows SDK or pass its full path." }
    return $candidate
}

$makeAppx = Find-SdkTool $MakeAppxPath "makeappx.exe"
$buildRoot = Join-Path $projectRoot "build-msix"
$staging = Join-Path $buildRoot "staging"
New-Item -ItemType Directory -Force -Path $staging | Out-Null
if ((Get-Item -LiteralPath $staging).Attributes -band [IO.FileAttributes]::ReparsePoint) { throw "Staging must not be a junction or symbolic link." }
# Only recreate our known staging directory; do not remove user-selected paths.
Remove-Item -LiteralPath $staging -Recurse -Force
New-Item -ItemType Directory -Path $staging | Out-Null
Copy-Item -LiteralPath $Executable -Destination (Join-Path $staging "WinIsland.exe")
Copy-Item -LiteralPath (Join-Path $projectRoot "THIRD_PARTY_NOTICES.txt") -Destination $staging
Copy-Item -LiteralPath (Join-Path $projectRoot "packaging\Assets") -Destination $staging -Recurse
$optionalFonts=Join-Path $projectRoot 'assets\fonts'
if(Test-Path -LiteralPath $optionalFonts) {
    Copy-Item -LiteralPath $optionalFonts -Destination (Join-Path $staging 'Assets') -Recurse -Force
}
[xml]$manifest = Get-Content -LiteralPath (Join-Path $projectRoot "packaging\AppxManifest.xml") -Raw
$manifest.Package.Identity.Publisher = $Publisher
$manifest.Save((Join-Path $staging "AppxManifest.xml"))
$package = Join-Path $buildRoot ("WinIsland_" + $manifest.Package.Identity.Version + "_x64.msix")
& $makeAppx pack /d $staging /p $package /o
if ($LASTEXITCODE -ne 0) { throw "MakeAppx failed package/schema validation." }

if ($CertificateThumbprint) {
    $thumbprint = $CertificateThumbprint -replace '\s', ''
    if ($thumbprint -notmatch '^[A-Fa-f0-9]{40}$') { throw "Invalid certificate thumbprint." }
    $certificate = Get-Item -LiteralPath ("Cert:\CurrentUser\My\" + $thumbprint)
    if ($certificate.Subject -ne $Publisher) { throw "Certificate subject must exactly match the package Publisher." }
    $signTool = Find-SdkTool $SignToolPath "signtool.exe"
    & $signTool sign /fd SHA256 /sha1 $thumbprint $package
    if ($LASTEXITCODE -ne 0) { throw "Package signing failed." }
    Write-Host "Signed package: $package"
} else {
    Write-Host "Unsigned package: $package"
    Write-Host "Sign with a certificate trusted by the test machine before installing. No certificates were created or installed."
}
Write-Host "Package creation does not install the app or enable notification access."
