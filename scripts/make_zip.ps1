# The portable zip for RecompLauncher (stop 81), which never runs installers: the same files as the installer
# (installer\payload, made by make_payload.ps1) plus recomplauncher.json, in one folder-less zip.
#
#   powershell -ExecutionPolicy Bypass -File scripts\make_zip.ps1   ->  out\installer\DoC-Recomp-<version>-windows-x64.zip
#
# Holds no game data: make_payload.ps1 checks the payload, and this script checks the same names again.

$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
$payload = Join-Path $repo 'installer\payload'
$exe = Join-Path $payload 'DoC Recomp.exe'
if (-not (Test-Path $exe)) { throw "no payload in $payload (run scripts\make_payload.ps1 first)" }
$version = [IO.File]::ReadAllText((Join-Path $repo 'VERSION')).Trim()
$made = (Get-Content (Join-Path $payload 'payload.txt') -TotalCount 1).Trim()
if ($made -ne "version $version") { throw "the payload is '$made', VERSION says $version (run scripts\make_payload.ps1)" }

$bad = @(Get-ChildItem $payload -Recurse -Force | Where-Object {
    ($_.PSIsContainer -and $_.Name -in 'generated', 'generated_overlays', 'game') -or
    (-not $_.PSIsContainer -and ($_.Name -match '^(S[CL][UEP][SM]|SCAJ)_\d' -or $_.Name -eq 'SYSTEM.CNF' -or $_.Extension -in '.iso', '.irx', '.elf'))
})
if ($bad.Count) { $bad | ForEach-Object { Write-Host "NOT ALLOWED in a release: $($_.FullName)" -ForegroundColor Red }; throw 'game data in the payload' }

Add-Type -AssemblyName System.IO.Compression.FileSystem, System.IO.Compression
$outDir = Join-Path $repo 'out\installer'
New-Item -ItemType Directory -Force $outDir | Out-Null
$zipPath = Join-Path $outDir "DoC-Recomp-$version-windows-x64.zip"
if (Test-Path $zipPath) { Remove-Item $zipPath }
$best = [IO.Compression.CompressionLevel]::Optimal
$zip = [IO.Compression.ZipFile]::Open($zipPath, [IO.Compression.ZipArchiveMode]::Create)
try {
    foreach ($f in Get-ChildItem $payload -Recurse -File -Force) {
        $rel = $f.FullName.Substring($payload.Length + 1) -replace '\\', '/'
        [void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, $f.FullName, $rel, $best)
    }
    [void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, (Join-Path $repo 'installer\recomplauncher.json'), 'recomplauncher.json', $best)
}
finally { $zip.Dispose() }
$mb = [math]::Round((Get-Item $zipPath).Length / 1MB, 1)
Write-Host "$zipPath ($mb MB)" -ForegroundColor Green
Write-Host "SHA-256 $((Get-FileHash $zipPath -Algorithm SHA256).Hash.ToLower())"
