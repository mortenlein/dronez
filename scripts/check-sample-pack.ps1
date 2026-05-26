# check-sample-pack.ps1
# Dronez — Sample Pack Readiness Check
#
# Scans public/samples/cello/<note>/ for variation files.
# Warns on missing notes, empty folders, and suspiciously small files.
# Run from the repo root:
#
#   scripts\check-sample-pack.ps1
#
# Or from anywhere by passing the repo root:
#
#   scripts\check-sample-pack.ps1 -RepoRoot C:\dev\repos\active\dronez

param(
    [string]$RepoRoot = ""
)

# Resolve repo root: default to the parent of the scripts\ folder
if ($RepoRoot -eq "") {
    $RepoRoot = Split-Path -Parent $PSScriptRoot
}

# ─── Constants ───────────────────────────────────────────────────────────────

$NOTES          = @("C2", "G2", "C3", "G3", "C4")
$SAMPLE_DIR     = Join-Path $RepoRoot "public\samples\cello"
$MIN_FILE_BYTES = 500KB   # < 500 KB for a "sustain" file is suspicious
$TARGET_MIN_VARIATIONS = 3

# ─── Colour helpers ──────────────────────────────────────────────────────────

function Write-OK    { param($msg) Write-Host $msg -ForegroundColor Green  }
function Write-Warn  { param($msg) Write-Host $msg -ForegroundColor Yellow }
function Write-Err   { param($msg) Write-Host $msg -ForegroundColor Red    }
function Write-Info  { param($msg) Write-Host $msg -ForegroundColor Cyan   }

# ─── Header ──────────────────────────────────────────────────────────────────

Write-Host ""
Write-Info "Dronez — Sample Pack Readiness Check"
Write-Info "====================================="
Write-Host "  Repo root  : $RepoRoot"
Write-Host "  Sample dir : $SAMPLE_DIR"
Write-Host ""

if (-not (Test-Path $SAMPLE_DIR)) {
    Write-Err "  ERROR: Sample directory not found: $SAMPLE_DIR"
    Write-Err "  Make sure you are running from the repo root, or pass -RepoRoot."
    exit 1
}

# ─── Per-note scan ───────────────────────────────────────────────────────────

$totalVariations = 0
$notesWithVariations = 0
$notesWithWarnings = 0
$allIssues = [System.Collections.Generic.List[string]]::new()

foreach ($note in $NOTES) {
    $noteDir  = Join-Path $SAMPLE_DIR $note
    $flatFile = Join-Path $SAMPLE_DIR "$note.mp3"

    # Collect variation files (wav + mp3, ignore .gitkeep)
    $variations = @()
    if (Test-Path $noteDir) {
        $variations = Get-ChildItem -Path $noteDir -File |
            Where-Object { $_.Extension -in @(".wav", ".mp3") } |
            Sort-Object Name
    }

    $varCount     = $variations.Count
    $hasFallback  = Test-Path $flatFile
    $noteOk       = $true
    $noteLines    = [System.Collections.Generic.List[string]]::new()

    # ── Header for this note
    $prefix = "  $note"

    if ($varCount -eq 0) {
        if ($hasFallback) {
            $flatSize = [math]::Round((Get-Item $flatFile).Length / 1MB, 1)
            $noteLines.Add("$prefix   0 variations   FALLBACK   (flat $note.mp3  $flatSize MB)")
            $allIssues.Add("$note : no variations — using flat fallback file")
        } else {
            $noteLines.Add("$prefix   0 variations   MISSING    (no flat fallback either!)")
            $allIssues.Add("$note : completely missing — no subdir variations and no flat file")
            $noteOk = $false
        }
        $notesWithWarnings++
    } else {
        $totalVariations += $varCount
        $notesWithVariations++

        # Build a compact file list
        $fileSummary = ($variations | ForEach-Object {
            $sizeMB = [math]::Round($_.Length / 1MB, 1)
            "$($_.Name) $($sizeMB) MB"
        }) -join ", "

        $statusTag = if ($varCount -ge $TARGET_MIN_VARIATIONS) { "OK" } else { "LOW" }
        $noteLines.Add("$prefix   $varCount variation$(if ($varCount -ne 1){'s'})   $statusTag   ($fileSummary)")

        if ($varCount -lt $TARGET_MIN_VARIATIONS) {
            $allIssues.Add("$note : only $varCount variation(s) — target is $TARGET_MIN_VARIATIONS+")
            $notesWithWarnings++
            $noteOk = $false
        }

        # Warn on suspiciously small files
        foreach ($f in $variations) {
            if ($f.Length -lt $MIN_FILE_BYTES) {
                $kb = [math]::Round($f.Length / 1KB, 0)
                $noteLines.Add("    WARNING: $($f.Name) is only $($kb) KB — expected 4–40 MB for a 10-20 s sustain")
                $allIssues.Add("$note/$($f.Name) : file too small ($($kb) KB) — may be a stub or corrupt export")
                $noteOk = $false
                $notesWithWarnings++
            }
        }
    }

    # Print note lines with colour
    foreach ($line in $noteLines) {
        if ($line -match "OK") {
            Write-OK $line
        } elseif ($line -match "WARNING|LOW|FALLBACK") {
            Write-Warn $line
        } elseif ($line -match "MISSING") {
            Write-Err $line
        } else {
            Write-Host $line
        }
    }
}

# ─── Summary ─────────────────────────────────────────────────────────────────

Write-Host ""
Write-Info "─────────────────────────────────────────"

if ($allIssues.Count -eq 0) {
    Write-OK "  All $($NOTES.Count) notes have $TARGET_MIN_VARIATIONS+ variations."
    Write-OK "  Total variations loaded: $totalVariations"
    Write-OK "  Sample pack is READY for the drone cloud engine."
} else {
    $ready = $notesWithVariations - ($notesWithWarnings - ($NOTES.Count - $notesWithVariations))
    Write-Warn "  $notesWithVariations / $($NOTES.Count) notes have at least one variation."
    Write-Warn "  $notesWithWarnings note(s) have warnings."
    Write-Host ""
    Write-Warn "  Issues to fix before the recording session is complete:"
    foreach ($issue in $allIssues) {
        Write-Warn "    - $issue"
    }
}

Write-Host ""

# ─── Next steps ──────────────────────────────────────────────────────────────

if ($allIssues.Count -gt 0) {
    Write-Info "Next steps:"
    Write-Host "  1. Record/import variations per docs\sample-recording-session.md"
    Write-Host "  2. Place files in  public\samples\cello\<NOTE>\var1.wav  etc."
    Write-Host "  3. Re-run this script until all notes show OK"
    Write-Host "  4. Then:  cd native\juce-processor"
    Write-Host "            .\build_windows.ps1"
    Write-Host "            .\install_vst3.ps1"
    Write-Host ""
}

# Exit code: 0 = ready, 1 = issues found
exit ($allIssues.Count -gt 0 ? 1 : 0)
