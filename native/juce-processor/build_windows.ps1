#!/usr/bin/env pwsh
<#
.SYNOPSIS
    Build the Dronez AudioProcessor on Windows.

.DESCRIPTION
    Configures with CMake (Visual Studio 17 2022 generator) and builds both
    the Standalone executable and the VST3 plugin bundle.

    If native/juce-spike/build/_deps/juce-src exists, JUCE is reused from
    there — no network download.  Otherwise FetchContent downloads JUCE 7.0.9
    (~90 MB) on first configure.

.PARAMETER Config
    Release (default) or Debug.

.PARAMETER Clean
    Delete build\ before configuring.

.PARAMETER Target
    "all" (default) — build Standalone + VST3
    "standalone"    — build only the Standalone app
    "vst3"          — build only the VST3 bundle

.EXAMPLE
    .\build_windows.ps1
    .\build_windows.ps1 -Config Debug
    .\build_windows.ps1 -Target standalone
    .\build_windows.ps1 -Clean
#>
param(
    [ValidateSet('Release','Debug')]
    [string] $Config = 'Release',
    [ValidateSet('all','standalone','vst3')]
    [string] $Target = 'all',
    [switch] $Clean
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

# ── Locate cmake ─────────────────────────────────────────────────────────────
$cmake = (Get-Command cmake -ErrorAction SilentlyContinue)?.Source

if (-not $cmake) {
    $vsBase  = 'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools'
    $bundled = Join-Path $vsBase 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
    if (Test-Path $bundled) {
        $cmake = $bundled
        Write-Host "[info] Using VS-bundled CMake: $cmake"
    } else {
        Write-Error "cmake not found on PATH or at expected VS path."
    }
}

# ── Paths ────────────────────────────────────────────────────────────────────
$root  = $PSScriptRoot
$build = Join-Path $root 'build'

if ($Clean -and (Test-Path $build)) {
    Write-Host "[info] Removing $build ..."
    Remove-Item -Recurse -Force $build
}

# ── Configure ────────────────────────────────────────────────────────────────
Write-Host "`n=== Configure ===" -ForegroundColor Cyan

$juceCache = Join-Path $root '..\juce-spike\build\_deps\juce-src\CMakeLists.txt'
if (Test-Path $juceCache) {
    Write-Host "[info] JUCE cache found — skipping network download."
} else {
    Write-Host "[info] JUCE cache not found — FetchContent will download ~90 MB."
}

& $cmake -G "Visual Studio 17 2022" -A x64 -S $root -B $build
if ($LASTEXITCODE -ne 0) { Write-Error "Configure failed." }

# ── Build ────────────────────────────────────────────────────────────────────
Write-Host "`n=== Build ($Config, target=$Target) ===" -ForegroundColor Cyan

$buildTargets = switch ($Target) {
    'standalone' { @('DronezProcessor_Standalone') }
    'vst3'       { @('DronezProcessor_VST3') }
    default      { @('DronezProcessor_Standalone', 'DronezProcessor_VST3') }
}

foreach ($t in $buildTargets) {
    Write-Host "`nBuilding: $t"
    & $cmake --build $build --config $Config --target $t --parallel
    if ($LASTEXITCODE -ne 0) {
        Write-Warning "Target $t failed (exit $LASTEXITCODE). Continuing..."
    }
}

# ── Report ──────────────────────────────────────────────────────────────────
Write-Host "`n=== Artifacts ===" -ForegroundColor Cyan

$exe = Get-ChildItem -Recurse -Filter 'Dronez.exe' $build -ErrorAction SilentlyContinue | Select-Object -First 1
if ($exe) {
    Write-Host "Standalone : $($exe.FullName)  ($([math]::Round($exe.Length/1MB,1)) MB)"
} else {
    Write-Warning "Standalone exe not found."
}

$vst3 = Get-ChildItem -Recurse -Filter 'Dronez.vst3' $build -ErrorAction SilentlyContinue | Select-Object -First 1
if (-not $vst3) {
    $vst3 = Get-ChildItem -Recurse -Filter '*.vst3' $build -ErrorAction SilentlyContinue | Select-Object -First 1
}
if ($vst3) {
    Write-Host "VST3       : $($vst3.FullName)"
} else {
    Write-Warning "VST3 bundle not found under $build."
}
