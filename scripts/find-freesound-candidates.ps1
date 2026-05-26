# find-freesound-candidates.ps1
# Dronez - Freesound sample candidate research
#
# Uses the official Freesound API and writes metadata-only candidate lists.
# This script never downloads audio files.
#
# Setup:
#   $env:FREESOUND_API_KEY = "your_api_key"
#
# Run from the repo root:
#   scripts\find-freesound-candidates.ps1

param(
    [string]$RepoRoot = "",
    [int]$MinDurationSeconds = 8,
    [int]$PageSize = 50,
    [int]$MaxPagesPerQuery = 2
)

if ($RepoRoot -eq "") {
    $RepoRoot = Split-Path -Parent $PSScriptRoot
}

$ErrorActionPreference = "Stop"

$API_KEY = $env:FREESOUND_API_KEY
$OUTPUT_DIR = Join-Path $RepoRoot "docs\sample-candidates"
$CSV_PATH = Join-Path $OUTPUT_DIR "freesound-candidates.csv"
$MD_PATH = Join-Path $OUTPUT_DIR "freesound-candidates.md"

$QUERIES = @(
    "cello drone",
    "cello sustain",
    "bowed cello",
    "bowed texture",
    "string drone",
    "ambient cello",
    "sul tasto cello",
    "harmonic cello"
)

$PREFERRED_TYPES = @("wav", "flac", "aiff", "aif")
$ALLOWED_LICENSE_CLASSES = @("CC0", "CC BY", "CC BY-NC")
$FIELDS = "id,name,username,license,duration,tags,previews,url,type,filesize,created,description"

function Write-OK    { param($msg) Write-Host $msg -ForegroundColor Green  }
function Write-Warn  { param($msg) Write-Host $msg -ForegroundColor Yellow }
function Write-Err   { param($msg) Write-Host $msg -ForegroundColor Red    }
function Write-Info  { param($msg) Write-Host $msg -ForegroundColor Cyan   }

function Normalize-License {
    param([string]$License)

    $value = ($License ?? "").Trim()
    $lower = $value.ToLowerInvariant()

    if ($lower -match "publicdomain/zero|creativecommons.org/publicdomain/zero|cc0|creative commons 0") {
        return "CC0"
    }

    if ($lower -match "by-nc|noncommercial|non-commercial") {
        return "CC BY-NC"
    }

    if ($lower -match "creativecommons.org/licenses/by/|attribution") {
        return "CC BY"
    }

    return "Other"
}

function Get-Attribution-Required {
    param([string]$LicenseClass)

    if ($LicenseClass -eq "CC BY" -or $LicenseClass -eq "CC BY-NC") {
        return "yes"
    }

    if ($LicenseClass -eq "CC0") {
        return "no"
    }

    return "review"
}

function Get-License-Use-Status {
    param([string]$LicenseClass)

    switch ($LicenseClass) {
        "CC0"      { return "Preferred - no attribution required" }
        "CC BY"    { return "Usable with attribution" }
        "CC BY-NC" { return "Research only - not suitable for commercial release without permission" }
        default    { return "Rejected - unsupported license" }
    }
}

function Get-Preview-Url {
    param($Previews)

    if ($null -eq $Previews) {
        return ""
    }

    $preferredKeys = @(
        "preview-hq-mp3",
        "preview-lq-mp3",
        "preview-hq-ogg",
        "preview-lq-ogg"
    )

    foreach ($key in $preferredKeys) {
        if ($Previews.PSObject.Properties.Name -contains $key) {
            return [string]$Previews.$key
        }
    }

    $first = $Previews.PSObject.Properties | Select-Object -First 1
    if ($null -ne $first) {
        return [string]$first.Value
    }

    return ""
}

function Escape-MarkdownCell {
    param([string]$Value)

    if ($null -eq $Value) {
        return ""
    }

    return ($Value -replace "\|", "\|" -replace "`r?`n", " ").Trim()
}

function Join-Tags {
    param($Tags)

    if ($null -eq $Tags) {
        return ""
    }

    return (($Tags | Select-Object -First 20) -join " ")
}

function Get-Type-Rank {
    param([string]$Type)

    $ext = ($Type ?? "").ToLowerInvariant()
    $index = [array]::IndexOf($PREFERRED_TYPES, $ext)

    if ($index -ge 0) {
        return $index
    }

    if ($ext -eq "mp3") {
        return 10
    }

    return 20
}

function Get-License-Rank {
    param([string]$LicenseClass)

    switch ($LicenseClass) {
        "CC0"      { return 0 }
        "CC BY"    { return 1 }
        "CC BY-NC" { return 5 }
        default    { return 99 }
    }
}

function New-Candidate {
    param(
        [string]$Query,
        $Sound
    )

    $licenseClass = Normalize-License $Sound.license
    $type = (($Sound.type ?? "") -as [string]).ToLowerInvariant()
    $duration = [double]($Sound.duration ?? 0)
    $freesoundUrl = if (($Sound.url ?? "") -ne "") { [string]$Sound.url } else { "https://freesound.org/s/$($Sound.id)/" }

    return [pscustomobject]@{
        query = $Query
        id = $Sound.id
        title = [string]$Sound.name
        creator = [string]$Sound.username
        license = [string]$Sound.license
        license_class = $licenseClass
        attribution_required = Get-Attribution-Required $licenseClass
        duration_seconds = [math]::Round($duration, 3)
        file_type = $type
        preferred_format = if ($PREFERRED_TYPES -contains $type) { "yes" } else { "no" }
        tags = Join-Tags $Sound.tags
        preview_url = Get-Preview-Url $Sound.previews
        freesound_page_url = $freesoundUrl
        use_status = Get-License-Use-Status $licenseClass
        created = [string]($Sound.created ?? "")
        filesize = $Sound.filesize
        license_rank = Get-License-Rank $licenseClass
        type_rank = Get-Type-Rank $type
    }
}

function Invoke-FreesoundSearch {
    param(
        [string]$Query,
        [int]$Page
    )

    $params = @{
        query = $Query
        filter = "duration:[$MinDurationSeconds TO *]"
        fields = $FIELDS
        sort = "score"
        page = $Page
        page_size = $PageSize
        group_by_pack = "1"
    }

    $queryString = ($params.GetEnumerator() | ForEach-Object {
        "{0}={1}" -f [uri]::EscapeDataString($_.Key), [uri]::EscapeDataString([string]$_.Value)
    }) -join "&"

    $uri = "https://freesound.org/apiv2/search/?$queryString"
    $headers = @{ Authorization = "Token $API_KEY" }

    return Invoke-RestMethod -Method Get -Uri $uri -Headers $headers
}

function Write-Outputs {
    param($Candidates)

    New-Item -ItemType Directory -Force -Path $OUTPUT_DIR | Out-Null

    $exportRows = $Candidates | Select-Object `
        title,
        creator,
        license,
        license_class,
        duration_seconds,
        file_type,
        preferred_format,
        tags,
        preview_url,
        freesound_page_url,
        attribution_required,
        use_status,
        query,
        id,
        created,
        filesize

    $exportRows | Export-Csv -Path $CSV_PATH -NoTypeInformation -Encoding UTF8

    $md = [System.Collections.Generic.List[string]]::new()
    $md.Add("# Freesound Sample Candidates")
    $md.Add("")
    $md.Add('Generated by `scripts/find-freesound-candidates.ps1`.')
    $md.Add("")
    $md.Add("This is a metadata-only research list. It does not include downloaded audio.")
    $md.Add("")
    $md.Add("## How To Get A Freesound API Key")
    $md.Add("")
    $md.Add("1. Create or log into a Freesound account.")
    $md.Add("2. Request an API credential at https://freesound.org/apiv2/apply.")
    $md.Add('3. Copy the value from the `Client secret/Api key` column.')
    $md.Add("4. Set it only in your local shell environment. Do not commit it.")
    $md.Add("")
    $md.Add('```powershell')
    $md.Add('$env:FREESOUND_API_KEY = "your_api_key_here"')
    $md.Add('```')
    $md.Add("")
    $md.Add("## How To Run")
    $md.Add("")
    $md.Add('```powershell')
    $md.Add("scripts\find-freesound-candidates.ps1")
    $md.Add('```')
    $md.Add("")
    $md.Add("Optional parameters:")
    $md.Add("")
    $md.Add('```powershell')
    $md.Add("scripts\find-freesound-candidates.ps1 -MinDurationSeconds 12 -PageSize 50 -MaxPagesPerQuery 3")
    $md.Add('```')
    $md.Add("")
    $md.Add("## Manual Review Checklist")
    $md.Add("")
    $md.Add("- Open the Freesound page URL and verify the displayed license.")
    $md.Add("- Listen to the preview for sustain length, bow noise, vibrato, loop identity, and background noise.")
    $md.Add('- Prefer `wav`, `flac`, `aiff`, or `aif` sources over `mp3`.')
    $md.Add("- Prefer CC0 first, then CC BY if attribution tracking is acceptable.")
    $md.Add("- Treat CC BY-NC as research-only unless explicit commercial permission is granted by the creator.")
    $md.Add("- Do not download or commit audio until the license and source quality have been reviewed.")
    $md.Add("")
    $md.Add("## Licensing Warning")
    $md.Add("")
    $md.Add("CC0 is the safest source class for Dronez. CC BY requires attribution in any redistributed product, sample pack, demo, or documentation where the sound is used. CC BY-NC is not suitable for commercial release without separate permission from the rights holder.")
    $md.Add("")
    $md.Add("Freesound API usage itself is subject to Freesound's API terms. This script is intended for research metadata gathering, not bulk downloading or redistribution.")
    $md.Add("")
    $md.Add("## Search Settings")
    $md.Add("")
    $md.Add("- Minimum duration: $MinDurationSeconds seconds")
    $md.Add("- Page size: $PageSize")
    $md.Add("- Max pages per query: $MaxPagesPerQuery")
    $md.Add("- Queries: $($QUERIES -join ', ')")
    $md.Add("- Result count: $($Candidates.Count)")
    $md.Add("")
    $md.Add("## Candidates")
    $md.Add("")
    $md.Add("| Title | Creator | License | Duration | Type | Attribution | Status | Tags | Preview | Freesound Page | Query |")
    $md.Add("|---|---|---|---:|---|---|---|---|---|---|---|")

    foreach ($row in $Candidates) {
        $title = Escape-MarkdownCell $row.title
        $creator = Escape-MarkdownCell $row.creator
        $license = Escape-MarkdownCell $row.license_class
        $duration = "{0:n1}s" -f $row.duration_seconds
        $type = Escape-MarkdownCell $row.file_type
        $attr = Escape-MarkdownCell $row.attribution_required
        $status = Escape-MarkdownCell $row.use_status
        $tags = Escape-MarkdownCell $row.tags
        $preview = if ($row.preview_url -ne "") { "[preview]($($row.preview_url))" } else { "" }
        $page = "[page]($($row.freesound_page_url))"
        $query = Escape-MarkdownCell $row.query

        $md.Add("| $title | $creator | $license | $duration | $type | $attr | $status | $tags | $preview | $page | $query |")
    }

    $md | Set-Content -Path $MD_PATH -Encoding UTF8
}

Write-Host ""
Write-Info "Dronez - Freesound Candidate Finder"
Write-Info "==================================="
Write-Host "  Repo root : $RepoRoot"
Write-Host "  Output    : $OUTPUT_DIR"
Write-Host ""

if ([string]::IsNullOrWhiteSpace($API_KEY)) {
    Write-Err "FREESOUND_API_KEY is not set."
    Write-Host ""
    Write-Host "Get a key from: https://freesound.org/apiv2/apply"
    Write-Host "Then run:"
    Write-Host '  $env:FREESOUND_API_KEY = "your_api_key_here"'
    Write-Host "  scripts\find-freesound-candidates.ps1"
    Write-Host ""
    Write-Host "No API key was written, no audio was downloaded, and no API request was made."
    exit 1
}

$candidatesById = @{}

foreach ($query in $QUERIES) {
    Write-Info "Searching: $query"

    for ($page = 1; $page -le $MaxPagesPerQuery; $page++) {
        try {
            $response = Invoke-FreesoundSearch -Query $query -Page $page
        } catch {
            Write-Warn "  Request failed for '$query' page ${page}: $($_.Exception.Message)"
            break
        }

        if ($null -eq $response.results -or $response.results.Count -eq 0) {
            Write-Warn "  No more results on page $page."
            break
        }

        foreach ($sound in $response.results) {
            $candidate = New-Candidate -Query $query -Sound $sound

            if ($candidate.duration_seconds -lt $MinDurationSeconds) {
                continue
            }

            if ($ALLOWED_LICENSE_CLASSES -notcontains $candidate.license_class) {
                continue
            }

            if (-not $candidatesById.ContainsKey([string]$candidate.id)) {
                $candidatesById[[string]$candidate.id] = $candidate
            }
        }
    }
}

$candidates = $candidatesById.Values |
    Sort-Object license_rank, type_rank, @{ Expression = "duration_seconds"; Descending = $true }, title

Write-Outputs -Candidates $candidates

Write-Host ""
Write-OK "Wrote $($candidates.Count) candidate(s)."
Write-Host "  CSV : $CSV_PATH"
Write-Host "  MD  : $MD_PATH"
Write-Host ""
Write-Warn "Reminder: this is a candidate list only. Manually verify license and quality before downloading any audio."
