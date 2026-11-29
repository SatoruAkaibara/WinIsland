param([string]$OutputPath = (Join-Path (Get-Location) "notification-diagnostics.json"))
$ErrorActionPreference = "Stop"
$package = Get-AppxPackage -Name "WinIsland.Desktop"
if (-not $package) { throw "Install the WinIsland MSIX first. The portable EXE has no package identity." }
$temporary = Join-Path ([IO.Path]::GetTempPath()) ("WinIsland-" + [guid]::NewGuid().ToString('N') + ".json")
try {
    Invoke-CommandInDesktopPackage -PackageFamilyName $package.PackageFamilyName -AppId "WinIsland" `
        -Command (Join-Path $package.InstallLocation "WinIsland.exe") `
        -Args ('--diagnose-notifications "' + $temporary + '"') -PreventBreakaway
    $deadline = (Get-Date).AddSeconds(15)
    $report = $null
    do {
        # The process creates the file before completing the small JSON write.
        if (Test-Path -LiteralPath $temporary) {
            try { $report = Get-Content -LiteralPath $temporary -Raw | ConvertFrom-Json } catch { }
        }
        if (-not $report) { Start-Sleep -Milliseconds 100 }
    } while (-not $report -and (Get-Date) -lt $deadline)
    if (-not $report) { throw "Packaged diagnostic process did not produce a report within 15 seconds." }
    $report | ConvertTo-Json | Set-Content -LiteralPath $OutputPath -Encoding UTF8
    $report | Format-List | Out-Host
    Write-Host "Saved access-only report: $OutputPath"
} finally {
    Remove-Item -LiteralPath $temporary -Force -ErrorAction SilentlyContinue
}
