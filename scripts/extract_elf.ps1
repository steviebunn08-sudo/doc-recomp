# Mounts your DoC ISO, reads SYSTEM.CNF to find the boot executable,
# and copies SYSTEM.CNF, the executable and any .IRX modules into game/.
# Usage: powershell -ExecutionPolicy Bypass -File scripts\extract_elf.ps1 -Iso "C:\path\to\game.iso"

param(
    [Parameter(Mandatory = $true)][string]$Iso
)

$ErrorActionPreference = "Stop"
$repo = Split-Path -Parent $PSScriptRoot
$dest = Join-Path $repo "game"
New-Item -ItemType Directory -Force -Path $dest | Out-Null

$isoPath = (Resolve-Path $Iso).Path
$image = Mount-DiskImage -ImagePath $isoPath -PassThru
try {
    $letter = ($image | Get-Volume).DriveLetter
    if (-not $letter) { throw "Mounted the ISO but Windows gave it no drive letter." }
    $root = "${letter}:\"

    $cnf = Join-Path $root "SYSTEM.CNF"
    if (-not (Test-Path $cnf)) { throw "SYSTEM.CNF not found at $root. Is this a PS2 disc image?" }
    Copy-Item $cnf $dest -Force

    # BOOT2 = cdrom0:\SLUS_xxx.xx;1
    $boot = Select-String -Path $cnf -Pattern '^\s*BOOT2\s*=\s*cdrom0:\\([^;]+)' | Select-Object -First 1
    if (-not $boot) { throw "No BOOT2 line in SYSTEM.CNF." }
    $elfName = $boot.Matches[0].Groups[1].Value.Trim()
    $elfSrc = Join-Path $root $elfName
    Copy-Item $elfSrc $dest -Force
    Write-Host "Boot executable: $elfName"

    $irx = Get-ChildItem -Path $root -Recurse -Include *.IRX -ErrorAction SilentlyContinue
    foreach ($m in $irx) { Copy-Item $m.FullName $dest -Force }
    Write-Host ("IOP modules copied: {0}" -f $irx.Count)

    Write-Host "Done. Files are in $dest"
}
finally {
    Dismount-DiskImage -ImagePath $isoPath | Out-Null
}
