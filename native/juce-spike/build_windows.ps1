#!/usr/bin/env pwsh
<#
.SYNOPSIS
    Build the Dronez JUCE spike on Windows.

.DESCRIPTION
    Locates Visual Studio 2022 Build Tools, configures with CMake (VS generator),
    then builds the DronezSpike standalone app.

    First run downloads JUCE 7.0.9 via FetchContent (~90 MB shallow clone).
    Subsequent runs skip the download and use the cache under build\_deps\.

.PARAMETER Config
    Build configuration: Release (default) or Debug.

.PARAMETER Clean
    If set, deletes the build\ folder before configuring.

.EXAMPLE
    .\build_windows.ps1
    .\build_windows.ps1 -Config Debug
    .\build_windows.ps1 -Clean
#>
param(
    [ValidateSet('Release','Debug')]
    [string] $Config = 'Release',
    [switch] $Clean
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

# ── Locate cmake ────────────────────────────────────────────────────────────────
# Try PATH first, then the VS-bundled copy.
$cmake = (Get-Command cmake -ErrorAction SilentlyContinue)?.Source

if (-not $cmake) {
    $vsBase = 'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools'
    $bundled = Join-Path $vsBase 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
    if (Test-Path $bundled) {
        $cmake = $bundled
        Write-Host "[info] Using VS-bundled CMake: $cmake"
    } else {
        Write-Error "cmake not found on PATH or at expected VS path. Install CMake or Visual Studio 2022 Build Tools."
    }
}

# ── Locate MSVC via vsdevcmd ────────────────────────────────────────────────────
$vsDevCmd = 'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat'
if (-not (Test-Path $vsDevCmd)) {
    Write-Error "VsDevCmd.bat not found — install Visual Studio 2022 Build Tools with C++ workload."
}

# ── Resolve paths ───────────────────────────────────────────────────────────────
$root  = $PSScriptRoot
$build = Join-Path $root 'build'

if ($Clean -and (Test-Path $build)) {
    Write-Host "[info] Removing $build ..."
    Remove-Item -Recurse -Force $build
}

# ── Configure ───────────────────────────────────────────────────────────────────
Write-Host ""
Write-Host "=== Configure (CMake + Visual Studio 17 2022) ===" -ForegroundColor Cyan
Write-Host "    Source : $root"
Write-Host "    Build  : $build"
Write-Host "    Config : $Config"
Write-Host ""
Write-Host "NOTE: First run downloads JUCE 7.0.9 (~90 MB). This can take several minutes."
Write-Host ""

& $cmake -G "Visual Studio 17 2022" -A x64 -S $root -B $build

if ($LASTEXITCODE -ne 0) {
    Write-Error "CMake configure failed (exit $LASTEXITCODE)."
}

# ── Build ────────────────────────────────────────────────────────────────────────
Write-Host ""
Write-Host "=== Build ===" -ForegroundColor Cyan
& $cmake --build $build --config $Config --parallel

if ($LASTEXITCODE -ne 0) {
    Write-Error "CMake build failed (exit $LASTEXITCODE)."
}

# ── Report ──────────────────────────────────────────────────────────────────────
$exe = Get-ChildItem -Recurse -Filter 'DronezSpike.exe' $build -ErrorAction SilentlyContinue | Select-Object -First 1
if ($exe) {
    Write-Host ""
    Write-Host "=== SUCCESS ===" -ForegroundColor Green
    Write-Host "Executable: $($exe.FullName)"
    Write-Host ""
    Write-Host "Run with:"
    Write-Host "    & '$($exe.FullName)'"
} else {
    Write-Host ""
    Write-Warning "Build reported success but DronezSpike.exe was not found under $build."
}
