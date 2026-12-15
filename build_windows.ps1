<#
  One-command Windows build for Skyrim LOD Studio.

  Usage (from a "Developer PowerShell for VS 2022"):
      .\build_windows.ps1 -QtDir "C:\Qt\6.7.3\msvc2019_64"

  Produces dist\SkyrimLODStudio.exe (with the Qt runtime beside it) and
  SkyrimLODStudio-win64.zip. Runs the test suite first and stops if it fails.
#>
param(
    [Parameter(Mandatory = $true)][string]$QtDir,
    [string]$Config = "Release"
)
$ErrorActionPreference = "Stop"
Set-Location $PSScriptRoot

if (-not (Test-Path "$QtDir\bin\windeployqt.exe")) {
    throw "windeployqt.exe not found under '$QtDir\bin'. Point -QtDir at the MSVC 64-bit kit, e.g. C:\Qt\6.7.3\msvc2019_64"
}
if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) { throw "cmake not found on PATH." }

cmake -S . -B build -DCMAKE_PREFIX_PATH="$QtDir" -DBUILD_TESTING=ON
if ($LASTEXITCODE) { throw "CMake configure failed" }
cmake --build build --config $Config
if ($LASTEXITCODE) { throw "Build failed" }
ctest --test-dir build -C $Config --output-on-failure
if ($LASTEXITCODE) { throw "Tests failed - not packaging" }

if (Test-Path dist) { Remove-Item dist -Recurse -Force }
cmake --install build --config $Config --prefix dist
if ($LASTEXITCODE) { throw "Install failed" }
& "$QtDir\bin\windeployqt.exe" --no-translations --no-system-d3d-compiler --no-opengl-sw "dist\SkyrimLODStudio.exe"
if ($LASTEXITCODE) { throw "windeployqt failed" }

if (Test-Path SkyrimLODStudio-win64.zip) { Remove-Item SkyrimLODStudio-win64.zip }
Compress-Archive -Path dist\* -DestinationPath SkyrimLODStudio-win64.zip
Write-Host "`nDone: $PWD\dist\SkyrimLODStudio.exe  (zip: SkyrimLODStudio-win64.zip)"
