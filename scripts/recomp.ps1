# Builds the function map, then recompiles the boot executable in game/.
# Output: generated/ (never commit it).
# Usage: powershell -ExecutionPolicy Bypass -File scripts\recomp.ps1 [-Iso <disc image>] [-Region <serial>]
# With -Iso (or an .iso in game\) it also recompiles the code overlays on the disc into generated_overlays\.
# Needs: Python 3 on PATH, and the tools built into out\tools (see README).

# -Region: another disc release with a folder in config\ (docs/plans/other-regions.md); configure with -DDOC_REGION too.

param([string]$Iso = "", [string]$Region = "SLUS-21419")

$ErrorActionPreference = "Stop"
$repo = Split-Path -Parent $PSScriptRoot
$tools = Join-Path $repo "out\tools"

function Find-Tool($name) {
    $hit = Get-ChildItem -Path $tools -Recurse -Filter "$name.exe" -ErrorAction SilentlyContinue | Select-Object -First 1
    if (-not $hit) { throw "$name.exe not found under $tools. Build the tools first (see README)." }
    return $hit.FullName
}

$recomp = Find-Tool "ps2_recomp"

$boot = $Region -replace '^(\w{4})-(\d{3})(\d{2})$', '$1_$2.$3' # SLUS-21419 -> SLUS_214.19
$elf = Join-Path $repo "game\$boot"
if (-not (Test-Path $elf)) { throw "game\$boot not found. Run scripts\extract_elf.ps1 first." }

Push-Location $repo
try {
    python -I tools\find_functions.py "game\$boot" "config\$Region\functions.csv" "config\$Region\overlay_calls.txt"
    if ($LASTEXITCODE -ne 0) { throw "Function finder failed." }

    if (Test-Path generated) { Remove-Item -Recurse -Force generated }
    New-Item -ItemType Directory -Path generated | Out-Null

    & $recomp "config\$Region\doc.toml"
    if ($LASTEXITCODE -ne 0) { throw "Recompiler failed." }

    if (-not $Iso) {
        $found = Get-ChildItem game -Filter *.iso -ErrorAction SilentlyContinue | Select-Object -First 1
        if ($found) { $Iso = $found.FullName }
    }
    if ($Iso) {
        python -I tools\recomp_overlays.py $Iso $recomp --region $Region
        if ($LASTEXITCODE -ne 0) { throw "Overlay recompile failed." }
    } else {
        Write-Host "No disc image given: skipped the code overlays, so bosses that use them will not work." -ForegroundColor Yellow
    }
}
finally { Pop-Location }

Write-Host "Recompiled output is in generated\ (not tracked by git)."
