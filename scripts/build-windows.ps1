param([ValidateSet("Release","Debug")][string]$Configuration = "Release")
$ErrorActionPreference = "Stop"
Set-Location (Split-Path $PSScriptRoot -Parent)
& cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DBUILD_TESTING=ON
if ($LASTEXITCODE -ne 0) { throw "CMake configuration failed" }
& cmake --build build --config $Configuration --parallel
if ($LASTEXITCODE -ne 0) { throw "Windows compilation failed" }
& ctest --test-dir build -C $Configuration --output-on-failure
if ($LASTEXITCODE -ne 0) { throw "Core tests failed" }
Write-Host "Built: $PWD\build\$Configuration\WinIsland.exe"
