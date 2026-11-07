# Fetches the PCSX2 source that kzvu (external/kzvu, PCSX2's microVU as a static library) is built from:
# exactly commit 646df006a4 (as pinned by PS2Recomp-Fixer), verified after checkout. Then builds kzvu.lib.
# PCSX2 is GPL-3.0-or-later; nothing from it is committed here (out/ is git-ignored).
$ErrorActionPreference = "Stop"
$repo = Split-Path -Parent $PSScriptRoot
$commit = '646df006a4688063e56c0826e7ea4b8bb0c112c4'
$dir = Join-Path $repo 'out\deps\pcsx2'
function Check($what) { if ($LASTEXITCODE -ne 0) { throw "$what failed (exit code $LASTEXITCODE)" } }
if (-not (Test-Path (Join-Path $dir 'pcsx2'))) {
    if (Test-Path $dir) { Remove-Item -Recurse -Force $dir }
    git init -q $dir
    git -C $dir fetch -q --depth 1 https://github.com/PCSX2/pcsx2.git $commit
    Check "fetching PCSX2 $commit"
    git -C $dir -c advice.detachedHead=false checkout -q FETCH_HEAD
}
$head = (git -C $dir rev-parse HEAD).Trim()
if ($head -ne $commit) { throw "PCSX2 checkout is $head, expected $commit" }
Write-Host "PCSX2 $commit ok"
cmake -S (Join-Path $repo 'external\kzvu') -B (Join-Path $repo 'out\kzvu') -A x64 -DKZVU_PCSX2_DIR="$dir" -DKZVU_PS2RECOMP_DIR="$(Join-Path $repo 'external\PS2Recomp')" -DKZVU_BUILD_TEST=ON
Check "configuring kzvu"
cmake --build (Join-Path $repo 'out\kzvu') --config Release --parallel
Check "building kzvu"
& (Join-Path $repo 'out\kzvu\Release\kzvu_test.exe') --no-bench
if ($LASTEXITCODE -ne 0) { throw "kzvu_test failed" }
# kzipu: PCSX2's IPU (MPEG-2 decoder) for the movies, from the same PCSX2 commit.
cmake -S (Join-Path $repo 'external\kzipu') -B (Join-Path $repo 'out\kzipu') -A x64 -DKZIPU_PCSX2_DIR="$dir" -DKZIPU_BUILD_TEST=OFF "-DKZ_ARCH_FLAG=/arch:AVX2"
Check "configuring kzipu"
cmake --build (Join-Path $repo 'out\kzipu') --config Release --parallel
Check "building kzipu"
Write-Host "kzvu.lib and kzipu.lib ready: reconfigure the game build to use PCSX2 microVU and the IPU (movies)"
