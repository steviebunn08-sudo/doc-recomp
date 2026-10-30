# Builds the function map, then recompiles the boot executable in game/.
# Output: generated/ (never commit it).
# Usage: powershell -ExecutionPolicy Bypass -File scripts\recomp.ps1
# Needs: Python 3 on PATH, and the tools built into out\tools (see README).

$ErrorActionPreference = "Stop"
$repo = Split-Path -Parent $PSScriptRoot
$tools = Join-Path $repo "out\tools"

function Find-Tool($name) {
    $hit = Get-ChildItem -Path $tools -Recurse -Filter "$name.exe" -ErrorAction SilentlyContinue | Select-Object -First 1
    if (-not $hit) { throw "$name.exe not found under $tools. Build the tools first (see README)." }
    return $hit.FullName
}

$recomp = Find-Tool "ps2_recomp"

$elf = Join-Path $repo "game\SLUS_214.19"
if (-not (Test-Path $elf)) { throw "game\SLUS_214.19 not found. Run scripts\extract_elf.ps1 first." }

Push-Location $repo
try {
    python -I tools\find_functions.py game\SLUS_214.19 config\functions.csv
    if ($LASTEXITCODE -ne 0) { throw "Function finder failed." }

    if (Test-Path generated) { Remove-Item -Recurse -Force generated }
    New-Item -ItemType Directory -Path generated | Out-Null

    & $recomp config\doc.toml
    if ($LASTEXITCODE -ne 0) { throw "Recompiler failed." }
}
finally { Pop-Location }

Write-Host "Recompiled output is in generated\ (not tracked by git)."
