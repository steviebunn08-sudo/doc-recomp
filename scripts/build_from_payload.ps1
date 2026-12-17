# Builds doc_recomp.exe from a release payload alone (installer plan, step 1 check, stop 75): what the launcher will
# do on the player's PC (step 2), written out as a script. Run it on a COPY of installer\payload (it writes into the
# folder it builds), ideally at a path with spaces in it.
#
#   powershell -ExecutionPolicy Bypass -File scripts\build_from_payload.ps1 -Dir "C:\Games\DoC Recomp test" -Iso <disc image> -LlvmMingw C:\dev\tools\llvm-mingw
#
# PATH is cut down to llvm-mingw, CMake, Ninja, Python and Windows itself, so the build cannot reach Visual Studio,
# git or anything else on this PC. Nothing is downloaded. Output: <Dir>\build\doc_recomp.exe, logs in <Dir>\build-logs.

param(
    [Parameter(Mandatory = $true)][string]$Dir,
    [Parameter(Mandatory = $true)][string]$Iso,
    [Parameter(Mandatory = $true)][string]$LlvmMingw
)

$ErrorActionPreference = 'Continue'
function Check($what) { if ($LASTEXITCODE -ne 0) { throw "$what failed (exit code $LASTEXITCODE)" } }
function ToolDir($name) {
    $c = Get-Command $name -ErrorAction SilentlyContinue | Select-Object -First 1
    if (-not $c) { throw "$name not found on PATH" }
    return Split-Path -Parent $c.Source
}

$Dir = (Resolve-Path $Dir).Path
$Iso = (Resolve-Path $Iso).Path
$src = Join-Path $Dir 'src'
$build = Join-Path $Dir 'build'
$logs = Join-Path $Dir 'build-logs'
$bin = Join-Path $Dir 'prebuilt\bin'
if (-not (Test-Path (Join-Path $src 'CMakeLists.txt'))) { throw "$Dir is not a payload copy (no src\CMakeLists.txt)" }
New-Item -ItemType Directory -Force $logs | Out-Null

# The real python.exe, not the Microsoft Store alias in WindowsApps (that folder holds other aliases too).
$python = (Get-Command python -All -ErrorAction SilentlyContinue | Where-Object { $_.Source -notlike '*\WindowsApps\*' } | Select-Object -First 1).Source
if (-not $python) { throw 'python not found on PATH' }
$env:PATH = (@((Join-Path $LlvmMingw 'bin'), (ToolDir cmake), (ToolDir ninja), (Split-Path -Parent $python),
    "$env:SystemRoot\System32", $env:SystemRoot, "$env:SystemRoot\System32\WindowsPowerShell\v1.0") -join ';')
foreach ($t in 'git', 'cl', 'link') { if (Get-Command $t -ErrorAction SilentlyContinue) { throw "$t is still reachable on the cut-down PATH" } }
Write-Host "PATH: $env:PATH"
$times = [ordered]@{}
$clock = [Diagnostics.Stopwatch]::StartNew()
function Lap($name) { $times[$name] = [math]::Round($clock.Elapsed.TotalSeconds); $clock.Restart() }

# 1. The boot executable from the disc (the launcher will read the ISO itself with runtime\iso9660.cpp).
Write-Host '=== 1/4 Executable from the disc'
$game = Join-Path $src 'game'
New-Item -ItemType Directory -Force $game | Out-Null
$image = Mount-DiskImage -ImagePath $Iso -PassThru
try {
    $root = "$(($image | Get-Volume).DriveLetter):\"
    $cnf = Get-Content (Join-Path $root 'SYSTEM.CNF') -Raw
    if ($cnf -notmatch 'BOOT2\s*=\s*cdrom0:\\([^;]+)') { throw 'no BOOT2 line in SYSTEM.CNF' }
    $elf = $Matches[1].Trim()
    # The release's config folder; the launcher has the same rule (kReleases in launcher\doc_launcher.cpp).
    $region = ($elf -replace '_', '-') -replace '\.', ''
    if ($region -ne 'SLUS-21419' -and $env:DOC_ALLOW_REGIONS -ne '1') { throw "this is not the US disc (boot executable $elf, expected SLUS_214.19); DOC_ALLOW_REGIONS=1 builds another release that has a config folder" }
    if (-not (Test-Path (Join-Path $src "config\$region\doc.toml"))) { throw "no config for this disc (boot executable $elf, config\$region)" }
    Copy-Item (Join-Path $root $elf) $game -Force
}
finally { Dismount-DiskImage -ImagePath $Iso | Out-Null }
Lap 'extract'

# 2. Recompile (as scripts\recomp.ps1, with the prebuilt recompiler).
Write-Host '=== 2/4 Recompiling'
$recomp = Join-Path $bin 'ps2_recomp.exe'
Push-Location $src
try {
    & $python -I tools\find_functions.py "game\$elf" "config\$region\functions.csv" "config\$region\overlay_calls.txt" *> (Join-Path $logs 'find_functions.log'); Check 'find_functions.py'
    if (Test-Path generated) { Remove-Item -Recurse -Force generated }
    New-Item -ItemType Directory generated | Out-Null
    & $recomp "config\$region\doc.toml" *> (Join-Path $logs 'recomp.log'); Check 'ps2_recomp'
    & $python -I tools\recomp_overlays.py $Iso $recomp --region $region *> (Join-Path $logs 'overlays.log'); Check 'recomp_overlays.py'
}
finally { Pop-Location }
Lap 'recompile'

# 3. Configure: everything from the payload, nothing fetched.
Write-Host '=== 3/4 Configuring'
$deps = (Join-Path $Dir 'deps') -replace '\\', '/'
$cfg = @('-S', $src, '-B', $build, '-G', 'Ninja', '-DCMAKE_BUILD_TYPE=Release', "-DDOC_REGION=$region",
    '-DCMAKE_C_COMPILER=clang', '-DCMAKE_CXX_COMPILER=clang++',
    "-DDOC_KZBRIDGE_DIR=$($bin -replace '\\', '/')",
    "-DDOC_MSVC_RUNTIME_DIR=$($bin -replace '\\', '/')",
    "-DDOC_PCSX2GS_DIR=$((Join-Path $Dir 'prebuilt\pcsx2gs') -replace '\\', '/')",
    '-DFETCHCONTENT_FULLY_DISCONNECTED=ON',
    "-DFETCHCONTENT_SOURCE_DIR_RAYLIB=$deps/raylib",
    "-DFFMPEG_PREBUILT_URL=$deps/ffmpeg-n7.1-241205-lgpl-amd64-doc.zip")
cmake @cfg *> (Join-Path $logs 'configure.log'); Check "configuring (see $logs\configure.log)"
Lap 'configure'

# 4. Build.
Write-Host '=== 4/4 Building'
cmake --build $build --parallel *> (Join-Path $logs 'build.log'); Check "building (see $logs\build.log)"
Lap 'build'

$exe = Join-Path $build 'doc_recomp.exe'
if (-not (Test-Path $exe)) { throw "no $exe" }
foreach ($k in $times.Keys) { Write-Host ("{0,-10} {1,5} s" -f $k, $times[$k]) }
Write-Host "Done: $exe" -ForegroundColor Green
