# Runs PS2Recomp's analyzer on the boot executable in game/ to produce
# config/doc.analyzed.toml, then runs the recompiler with config/doc.toml
# (or the analyzed config if doc.toml doesn't exist yet). Output: generated/
# Usage: powershell -ExecutionPolicy Bypass -File scripts\recomp.ps1

$ErrorActionPreference = "Stop"
$repo = Split-Path -Parent $PSScriptRoot
$tools = Join-Path $repo "out\tools"

function Find-Tool($name) {
    $hit = Get-ChildItem -Path $tools -Recurse -Filter "$name.exe" -ErrorAction SilentlyContinue | Select-Object -First 1
    if (-not $hit) { throw "$name.exe not found under $tools. Build the tools first (see README)." }
    return $hit.FullName
}

$analyzer = Find-Tool "ps2_analyzer"
$recomp = Find-Tool "ps2_recomp"

$elf = Get-ChildItem -Path (Join-Path $repo "game") -Filter "S??S_*" | Select-Object -First 1
if (-not $elf) { throw "No SLUS_/SLES_ executable in game\. Run scripts\extract_elf.ps1 first." }

$analyzed = Join-Path $repo "config\doc.analyzed.toml"
& $analyzer $elf.FullName $analyzed
if ($LASTEXITCODE -ne 0) { throw "Analyzer failed." }

$config = Join-Path $repo "config\doc.toml"
if (-not (Test-Path $config)) {
    Write-Host "No config\doc.toml yet; using the analyzer output as-is."
    $config = $analyzed
}

New-Item -ItemType Directory -Force -Path (Join-Path $repo "generated") | Out-Null
Push-Location $repo
try {
    & $recomp $config
    if ($LASTEXITCODE -ne 0) { throw "Recompiler failed." }
}
finally { Pop-Location }

Write-Host "Recompiled output is in generated\ (not tracked by git)."
