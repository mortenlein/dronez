<#
.SYNOPSIS
    Install Dronez VST3 to the Windows user VST3 folder and copy cello samples
    into the plugin bundle so the plugin finds them without extra configuration.

.DESCRIPTION
    Step 1: copies the built Dronez.vst3 bundle to
              %LOCALAPPDATA%\Programs\Common\VST3\Dronez.vst3

    Step 2: copies public\samples\cello\*.mp3 into
              Dronez.vst3\Contents\Resources\samples\cello\
            This is the first path checked by findSamplesDir() when the plugin
            runs inside a DAW.

    Run once after each build to keep the installed plugin in sync.

.PARAMETER Config
    Release (default) or Debug.

.PARAMETER SamplesOnly
    Skip the plugin bundle copy; only refresh samples inside an already-installed
    bundle.  Useful after editing samples without rebuilding the plugin.

.EXAMPLE
    .\install_vst3.ps1
    .\install_vst3.ps1 -Config Debug
    .\install_vst3.ps1 -SamplesOnly
#>
param(
    [ValidateSet('Release','Debug')]
    [string] $Config = 'Release',
    [switch] $SamplesOnly
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

# Paths
$scriptDir   = $PSScriptRoot
$repoRoot    = (Resolve-Path (Join-Path $scriptDir '..\..')).Path

$srcBundle   = Join-Path $scriptDir "build\DronezProcessor_artefacts\$Config\VST3\Dronez.vst3"
$vst3Folder  = "$env:LOCALAPPDATA\Programs\Common\VST3"
$dstBundle   = "$vst3Folder\Dronez.vst3"

$samplesRepo = Join-Path $repoRoot "public\samples\cello"
$samplesDst  = "$dstBundle\Contents\Resources\samples\cello"

# Step 1: copy plugin bundle
if (-not $SamplesOnly)
{
    if (-not (Test-Path $srcBundle))
    {
        Write-Error ("VST3 bundle not found: $srcBundle`n" +
                     "Build it first: cd native\juce-processor && .\build_windows.ps1 -Target vst3")
    }

    Write-Host "[1/2] Installing VST3 bundle..."
    Write-Host "      From: $srcBundle"
    Write-Host "      To:   $vst3Folder"

    New-Item -ItemType Directory -Force $vst3Folder | Out-Null

    if (Test-Path $dstBundle)
    {
        Write-Host "      Removing previous install..."
        Remove-Item -Recurse -Force $dstBundle
    }

    Copy-Item -Recurse $srcBundle $vst3Folder
    Write-Host "      Plugin installed."
}
else
{
    Write-Host "[1/2] Skipped (-SamplesOnly)"
    if (-not (Test-Path $dstBundle))
    {
        Write-Error "Plugin bundle not found at $dstBundle - run without -SamplesOnly first."
    }
}

# Step 2: copy cello samples into bundle Resources
Write-Host "[2/2] Copying cello samples into plugin bundle..."
Write-Host "      From: $samplesRepo"
Write-Host "      To:   $samplesDst"

if (-not (Test-Path $samplesRepo))
{
    Write-Host ""
    Write-Warning ("Sample source not found: $samplesRepo`n" +
                   "Samples were NOT copied. The plugin will open with no audio.`n" +
                   "To fix manually:`n" +
                   "  - Copy C2.mp3 G2.mp3 C3.mp3 G3.mp3 C4.mp3 to: $samplesDst`n" +
                   "  - OR set env var DRONEZ_SAMPLE_DIR=<folder containing .mp3 files>")
}
else
{
    New-Item -ItemType Directory -Force $samplesDst | Out-Null
    Copy-Item (Join-Path $samplesRepo '*.mp3') $samplesDst -Force
    $count = (Get-ChildItem $samplesDst -Filter '*.mp3').Count
    Write-Host "      $count MP3 file(s) copied."
}

# Summary
Write-Host ""
Write-Host "Done." -ForegroundColor Green
Write-Host ""
Write-Host "  Plugin:  $dstBundle"
Write-Host "  Samples: $samplesDst"
Write-Host ""
Write-Host "Next steps:"
Write-Host "  1. Rescan VST3 plugins in your DAW (see README.md for DAW-specific steps)"
Write-Host "  2. Load Dronez as an Instrument on a MIDI track"
Write-Host "  3. The plugin editor should show 'Cello sampler (looping, xfade boundary)'"
Write-Host "  4. Press START DRONE or send a MIDI note-on to hear audio"
Write-Host ""
Write-Host "Tip: re-run after each build to keep the installed plugin in sync."
