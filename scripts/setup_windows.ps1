# One-shot Windows setup: patch PS2Recomp, fetch and build the PCSX2 parts (VU, movie decoder, hardware GS), build
# the recompiler, pull the executable from your ISO, recompile it, and build doc_recomp.exe.
#
# Usage (from the repo folder, in PowerShell):
#   powershell -ExecutionPolicy Bypass -File scripts\setup_windows.ps1 -Iso "C:\path\to\Dirge of Cerberus - Final Fantasy VII (USA).iso"
#
# Safe to run again: every step skips or redoes its work cleanly. It downloads PS2Recomp, PCSX2 (commit 646df006a4)
# and PS2Recomp-Fixer (commit cc3b5e1) into git-ignored folders; nothing from your disc leaves your PC.
# Needs on PATH: git, cmake, python. Needs Visual Studio (or Build Tools) with
# the "Desktop development with C++" workload.

param(
    [Parameter(Mandatory = $true)][string]$Iso
)

# Native tools write progress to stderr; don't let PowerShell treat that as fatal.
$ErrorActionPreference = "Continue"
$repo = Split-Path -Parent $PSScriptRoot
Set-Location $repo

function Step($message) { Write-Host "`n=== $message ===" -ForegroundColor Cyan }
function Check($what) {
    if ($LASTEXITCODE -ne 0) {
        Write-Host "`nFAILED: $what (exit code $LASTEXITCODE)" -ForegroundColor Red
        Write-Host "Copy the output above into the chat." -ForegroundColor Red
        exit 1
    }
}

Step "1/7 Checking tools"
foreach ($tool in "git", "cmake", "python") {
    if (-not (Get-Command $tool -ErrorAction SilentlyContinue)) {
        Write-Host "$tool was not found. Install it (tick 'Add to PATH'), then open a NEW PowerShell window." -ForegroundColor Red
        exit 1
    }
}
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = $null
if (Test-Path $vswhere) {
    $vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property displayName
}
if (-not $vs) {
    Write-Host "Visual Studio C++ tools were not found." -ForegroundColor Red
    Write-Host "Install 'Build Tools for Visual Studio' from https://visualstudio.microsoft.com/downloads/" -ForegroundColor Red
    Write-Host "and tick 'Desktop development with C++' (or add it to your Visual Studio via Visual Studio Installer > Modify)." -ForegroundColor Red
    exit 1
}
Write-Host "C++ compiler: $vs"
# A previous run without the C++ tools leaves CMake caches that pin the wrong
# generator (NMake); remove them so CMake picks Visual Studio this time.
foreach ($dir in "out\tools", "out\game") {
    $cache = Join-Path $dir "CMakeCache.txt"
    if ((Test-Path $cache) -and (Select-String -Path $cache -Pattern "CMAKE_GENERATOR:INTERNAL=NMake" -Quiet)) {
        Remove-Item -Recurse -Force $dir
        Write-Host "removed stale $dir from an earlier failed run"
    }
}
if (-not (Test-Path $Iso)) {
    Write-Host "ISO not found: $Iso" -ForegroundColor Red
    exit 1
}
$Iso = (Resolve-Path $Iso).Path
Write-Host "git, cmake, python found. ISO: $Iso"

Step "2/7 Fetching PS2Recomp and applying our patches"
git submodule update --init --recursive
Check "git submodule update"
# Windows Git converts line endings by default, which stops patches applying.
# Check the submodule out with the repository's own (LF) line endings.
git -C external/PS2Recomp config core.autocrlf false
git -C external/PS2Recomp rm --cached -r --quiet .
git -C external/PS2Recomp reset --hard --quiet
Check "resetting external/PS2Recomp"
# Files a patch added on an earlier run (and the list of applied patches) are untracked: remove them too.
git -C external/PS2Recomp clean -fdq
Check "cleaning external/PS2Recomp"
# CMake reads this list when it configures the game, so it doesn't try to apply the patches a second time.
$stamp = "external\PS2Recomp\.applied-patches"
foreach ($patch in Get-ChildItem "patches\ps2recomp\*.patch" | Sort-Object Name) {
    git -C external/PS2Recomp apply --whitespace=nowarn $patch.FullName
    Check "applying $($patch.Name)"
    Add-Content -Path $stamp -Value $patch.Name
    Write-Host "applied $($patch.Name)"
}

Step "3/7 Fetching and building the PCSX2 parts (10-20 minutes the first time)"
# VU0/VU1 on PCSX2's microVU (kzvu) and PCSX2's IPU for the movies (kzipu), both from PCSX2's own source.
powershell -ExecutionPolicy Bypass -File scripts\fetch_pcsx2.ps1
Check "building kzvu and kzipu (scripts\fetch_pcsx2.ps1)"
# PCSX2's hardware GS, the default renderer, from PS2Recomp-Fixer's subset of PCSX2.
powershell -ExecutionPolicy Bypass -File scripts\fetch_pcsx2gs.ps1
Check "building pcsx2gs.dll (scripts\fetch_pcsx2gs.ps1)"

Step "4/7 Building the recompiler (a few minutes the first time)"
cmake -S external/PS2Recomp -B out/tools -DPS2X_BUILD_RUNTIME=OFF -DPS2X_BUILD_STUDIO=OFF -DPS2X_BUILD_TEST=OFF
Check "configuring the recompiler"
cmake --build out/tools --config Release --target ps2_recomp --parallel
Check "building the recompiler"

Step "5/7 Copying the game executable out of the ISO"
powershell -ExecutionPolicy Bypass -File scripts\extract_elf.ps1 -Iso $Iso
Check "extracting the executable"

Step "6/7 Recompiling the game code and its code overlays (a few minutes)"
powershell -ExecutionPolicy Bypass -File scripts\recomp.ps1 -Iso $Iso
Check "recompiling"

Step "7/7 Building doc_recomp.exe (the long one: 20-60 minutes)"
cmake -S . -B out/game
Check "configuring the game build"
cmake --build out/game --config Release --parallel
Check "building the game"

$exe = Get-ChildItem -Path out\game -Recurse -Filter doc_recomp.exe | Select-Object -First 1
Write-Host "`nDone: $($exe.FullName)" -ForegroundColor Green
Write-Host "Run it with:" -ForegroundColor Green
Write-Host "  & `"$($exe.FullName)`" `"$Iso`"" -ForegroundColor Green
