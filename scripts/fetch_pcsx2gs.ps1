# Fetches PS2Recomp-Fixer (She39, GPL-3.0) at the pinned commit and builds pcsx2gs.dll from its vendored subset of
# PCSX2 (commit 2954ebe, GPL-3.0-or-later): PCSX2's hardware GS, the port's default renderer. The bridge that talks to
# it is already in runtime/pcsx2gs. Nothing fetched here is committed (out/ is git-ignored).
#
#   powershell -ExecutionPolicy Bypass -File scripts\fetch_pcsx2gs.ps1
#
# Output: out\pcsx2gs\Release\pcsx2gs.dll with resources\ and shadercache_pcsx2\ next to it. The game build copies
# them next to doc_recomp.exe (it looks for the DLL when CMake configures, so build this first). Safe to run again.
$ErrorActionPreference = "Stop"
$repo = Split-Path -Parent $PSScriptRoot
$commit = 'cc3b5e17f43254db8a06c829172b14b7014e9d52'
$dir = Join-Path $repo 'out\deps\fixer'
$src = Join-Path $dir 'third_party\src\pcsx2gs\pcsx2-gs'
$build = Join-Path $repo 'out\pcsx2gs'

function Check($what) { if ($LASTEXITCODE -ne 0) { throw "$what failed (exit code $LASTEXITCODE)" } }

if (-not (Test-Path $src)) {
    if (Test-Path $dir) { Remove-Item -Recurse -Force $dir }
    git init -q $dir
    Check "git init"
    git -C $dir fetch -q --depth 1 https://github.com/w1284603830/PS2Recomp-Fixer.git $commit
    Check "fetching PS2Recomp-Fixer $commit"
    git -C $dir -c advice.detachedHead=false checkout -q FETCH_HEAD
    Check "checking out PS2Recomp-Fixer"
}
$head = (git -C $dir rev-parse HEAD).Trim()
if ($head -ne $commit) { throw "PS2Recomp-Fixer checkout is $head, expected $commit" }
Write-Host "PS2Recomp-Fixer $commit ok"

# Ours: fixes to the fetched PCSX2 GS, kept in patches\pcsx2gs (applied once; skipped when already in).
foreach ($patch in Get-ChildItem (Join-Path $repo 'patches\pcsx2gs') -Filter '*.patch' | Sort-Object Name) {
    git -C $dir apply --reverse --check $patch.FullName 2>$null
    if ($LASTEXITCODE -eq 0) { Write-Host "already applied: $($patch.Name)"; continue }
    git -C $dir apply $patch.FullName
    Check "applying $($patch.Name)"
    Write-Host "applied: $($patch.Name)"
}

cmake -S $src -B $build -A x64
Check "configuring pcsx2gs"
cmake --build $build --config Release --target pcsx2gs --parallel
Check "building pcsx2gs"
$dll = Join-Path $build 'Release\pcsx2gs.dll'
if (-not (Test-Path $dll)) { throw "pcsx2gs.dll was not produced at $dll" }
Write-Host "pcsx2gs.dll ready: $dll"
