$ErrorActionPreference = "Stop"
if ($env:GITHUB_ACTIONS -ne "true") { throw "This test changes certificate trust only on disposable GitHub runners. Follow INSTALL.md on a personal PC." }
$root = Split-Path $PSScriptRoot -Parent
$kit = Join-Path $root "build-msix\notification-test"
$publicCertificate = Join-Path $kit "WinIslandDev.cer"
if (Get-AppxPackage -Name "WinIsland.Desktop") { throw "Refusing to replace an existing installation in the test environment." }
$certificate = $null
$installed = $false
try {
    $certificate = Import-Certificate -FilePath $publicCertificate -CertStoreLocation "Cert:\LocalMachine\TrustedPeople"
    & (Join-Path $kit "install-dev-package.ps1")
    $installed = $true
    $report = Join-Path $kit "CI-package-diagnostics.json"
    & (Join-Path $kit "notification-diagnostics.ps1") -OutputPath $report
    $state = Get-Content -LiteralPath $report -Raw | ConvertFrom-Json
    if (-not $state.hasPackageIdentity) { throw "The installed diagnostic process has no package identity." }
    Write-Host "PASS: signed MSIX installed and executable launched with package identity."
    if (-not $state.listenerAvailable) { Write-Warning "Notification listener is unavailable on this hosted Server runner. See diagnostic HRESULT. Windows 11 testing remains required." }
    if ($env:GITHUB_STEP_SUMMARY) {
        "Signed MSIX installation and packaged executable identity: passed. Listener API available on runner: $($state.listenerAvailable). Access: $($state.accessStatus). No permission requested or notification content read." | Add-Content $env:GITHUB_STEP_SUMMARY
    }
} finally {
    if ($installed) { Get-AppxPackage -Name "WinIsland.Desktop" | Remove-AppxPackage }
    if ($certificate) { Remove-Item -LiteralPath ("Cert:\LocalMachine\TrustedPeople\" + $certificate.Thumbprint) -Force }
}
