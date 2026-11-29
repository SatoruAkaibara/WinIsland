param([string]$Executable)
$ErrorActionPreference = "Stop"
$root = Split-Path $PSScriptRoot -Parent
[xml]$manifest = Get-Content (Join-Path $root "packaging\AppxManifest.xml") -Raw
$publisher = [string]$manifest.Package.Identity.Publisher
$version = [string]$manifest.Package.Identity.Version
$output = Join-Path $root "build-msix\notification-test"
New-Item -ItemType Directory -Force -Path $output | Out-Null
if ((Get-Item $output).Attributes -band [IO.FileAttributes]::ReparsePoint) { throw "Output must not be a reparse point." }
$certificate = $null
try {
    # Private key is non-exportable and never included in an artifact.
    $certificate = New-SelfSignedCertificate -Type Custom -Subject $publisher `
        -FriendlyName "WinIsland development $version" -KeyUsage DigitalSignature `
        -KeyAlgorithm RSA -KeyLength 2048 -HashAlgorithm SHA256 -KeyExportPolicy NonExportable `
        -CertStoreLocation "Cert:\CurrentUser\My" -NotAfter (Get-Date).AddDays(14) `
        -TextExtension @("2.5.29.37={text}1.3.6.1.5.5.7.3.3", "2.5.29.19={text}")
    & (Join-Path $PSScriptRoot "build-msix.ps1") -Executable $Executable `
        -Publisher $publisher -CertificateThumbprint $certificate.Thumbprint
    $package = Join-Path $root "build-msix\WinIsland_${version}_x64.msix"
    Copy-Item -LiteralPath $package -Destination $output -Force
    $publicCertificate = Join-Path $output "WinIslandDev.cer"
    Export-Certificate -Cert $certificate -FilePath $publicCertificate -Force | Out-Null
    Copy-Item (Join-Path $PSScriptRoot "install-dev-package.ps1") $output -Force
    Copy-Item (Join-Path $PSScriptRoot "notification-diagnostics.ps1") $output -Force
    Copy-Item (Join-Path $root "THIRD_PARTY_NOTICES.txt") $output -Force
    $packageHash = (Get-FileHash -LiteralPath $package -Algorithm SHA256).Hash
    $certificateHash = (Get-FileHash -LiteralPath $publicCertificate -Algorithm SHA256).Hash
    @"
# WinIsland $version notification test

Windows 11 x64. This is a development build signed by a temporary self-signed
certificate, not a Store release. Download only from your own successful Actions run.
The signing private key is not included. The certificate expires $($certificate.NotAfter.ToUniversalTime().ToString('u')).

Publisher: $publisher
Certificate SHA-1 thumbprint: $($certificate.Thumbprint)
Certificate file SHA-256: $certificateHash
MSIX SHA-256: $packageHash

1. Quit any running WinIsland portable copy using its tray menu.
2. Review WinIslandDev.cer and compare its thumbprint with this Actions run's
   job summary. To trust this development signer, double-click the CER, choose
   Install Certificate > Local Machine > Place all certificates in the following
   store > Trusted People. This needs administrator access. Use Trusted People,
   not Trusted Root Certification Authorities. Trusting it permits packages signed
   by this specific certificate; remove it after testing.
3. Open Windows PowerShell in this extracted folder and run:
   .\install-dev-package.ps1
   The script checks the package signature and installs it; it does not trust a
   certificate, alter execution policy, disable Windows protections, or elevate itself.
   If your policy blocks scripts, double-click the MSIX to install instead.
4. Start WinIsland from the Windows Start menu. Right-click its tray icon and
   enable Notification previews. Allow the Windows permission prompt.
5. Choose Send test notification. Look for both the real Windows notification
   and an island preview. Hover pauses the preview; X dismisses only its preview.
   Also test a notification from another app. Focus/Do not disturb or Windows
   notification settings can suppress banners.
6. If needed run .\notification-diagnostics.ps1. Its JSON contains package/API
   access state only, never notification text. Send the error code if access fails.

Previews are off each app launch. Existing Notification Center history is not read.
Do not describe a successful install as proof of interactive notification delivery.

To uninstall: Settings > Apps > Installed apps > WinIsland > Uninstall.
After testing remove only this certificate (administrator PowerShell):
Remove-Item 'Cert:\LocalMachine\TrustedPeople\$($certificate.Thumbprint)'

Each CI run creates a new certificate. An update may need the new certificate to
be reviewed and trusted, and the old build uninstalled if Windows rejects an update.
"@ | Set-Content (Join-Path $output "INSTALL.md") -Encoding UTF8
    if ($env:GITHUB_STEP_SUMMARY) {
        @"
## Notification development package
- Publisher: $publisher
- Certificate thumbprint: $($certificate.Thumbprint)
- CER SHA-256: $certificateHash
- MSIX SHA-256: $packageHash
- Expires (UTC): $($certificate.NotAfter.ToUniversalTime().ToString('u'))
- Download WinIsland-notification-test and follow INSTALL.md on Windows 11.
- Interactive permission and notification delivery still require a Windows 11 test.
"@ | Add-Content $env:GITHUB_STEP_SUMMARY
    }
} finally {
    if ($certificate) { Remove-Item -LiteralPath ("Cert:\CurrentUser\My\" + $certificate.Thumbprint) -Force }
}
Write-Host "Development test kit: $output"
