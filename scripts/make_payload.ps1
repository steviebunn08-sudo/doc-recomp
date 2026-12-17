# Fills installer\payload\ with what the release installer copies to the player's PC (installer plan, step 1, stop 75):
# the prebuilt parts that hold no game code, the build files, the library sources the build uses, and the licences.
# The player's PC then builds the game from the payload alone with llvm-mingw, CMake, Ninja and Python (fetched by
# the launcher, step 2); scripts\build_from_payload.ps1 does that build here, to check a payload.
#
#   powershell -ExecutionPolicy Bypass -File scripts\make_payload.ps1 [-SkipBuild]
#
# Needs a finished developer build first (scripts\setup_windows.ps1, kzbridge as in runtime\kzbridge\CMakeLists.txt,
# and one game configure so out\game holds the library sources and the FFmpeg package). Without -SkipBuild it brings
# pcsx2gs.dll, kzbridge.dll and the recompiler up to date with MSVC first.
#
# Never copied: game\, generated\, generated_overlays\, out\game: anything made from the disc. The script checks the
# finished payload for them and fails if one is there.
#
# Layout (installed as is into the game's folder):
#   DoC Recomp.exe (the launcher, launcher\: builds the game on the first start, then starts it, stop 76)
#   LICENSE, THIRD_PARTY.txt, payload.txt (versions and SHA-256 of the prebuilt files)
#   prebuilt\bin\      ps2_recomp.exe, kzbridge.dll + kzbridge.lib, Microsoft's C++ runtime DLLs
#   prebuilt\pcsx2gs\  pcsx2gs.dll, resources\, shadercache_pcsx2\
#   src\               CMakeLists.txt, cmake\, config\, runtime\, tools\ (the two recompile scripts), assets\input-prompts, assets\branding\app_icon.ico,
#                      external\PS2Recomp (every patch in patches\ps2recomp already applied), external\kzvu, external\kzipu
#   deps\              raylib sources; the part of the FFmpeg package the game uses (.zip, section 4)
#   licenses\          the licence texts of everything above

param([switch]$SkipBuild)

# 'Continue': Windows PowerShell 5.1 turns git's progress text on stderr into a terminating error under 'Stop'.
$ErrorActionPreference = 'Continue'
$repo = Split-Path -Parent $PSScriptRoot
$out = Join-Path $repo 'installer\payload'
$ffmpegZip = 'ffmpeg-n7.1-241205-lgpl-amd64-doc.zip' # the name the launcher and build_from_payload.ps1 pass to CMake

function Check($what) { if ($LASTEXITCODE -ne 0) { throw "$what failed (exit code $LASTEXITCODE)" } }
function Need($path) { if (-not (Test-Path $path)) { throw "missing: $path (see the header of this script)" }; return $path }
# robocopy: exit codes below 8 mean success. /XD and /XF take names (any depth) or full paths.
function Copy-Tree($from, $to, [string[]]$skipDirs = @(), [string[]]$skipFiles = @()) {
    $rc = @($from, $to, '/E', '/NFL', '/NDL', '/NJH', '/NJS', '/NP', '/R:1', '/W:1', '/XD', '.git') + $skipDirs
    if ($skipFiles.Count) { $rc += @('/XF') + $skipFiles }
    & robocopy @rc | Out-Null
    if ($LASTEXITCODE -ge 8) { throw "copying $from failed (robocopy $LASTEXITCODE)" }
    $global:LASTEXITCODE = 0
}
function Copy-One($from, $toDir, $name = $null) {
    New-Item -ItemType Directory -Force $toDir | Out-Null
    if (-not $name) { $name = Split-Path -Leaf $from }
    Copy-Item (Need $from) (Join-Path $toDir $name) -Force
}

# --- 1. The prebuilt parts, brought up to date with MSVC -------------------------------------------------------------
$gsDir = Join-Path $repo 'out\pcsx2gs\Release'
$kzbDir = Join-Path $repo 'out\kzbridge\Release'
$recomp = Join-Path $repo 'out\tools\ps2xRecomp\Release\ps2_recomp.exe'
if (-not $SkipBuild) {
    Write-Host '=== Building pcsx2gs.dll, kzbridge.dll and the recompiler (MSVC, incremental)'
    cmake --build (Join-Path $repo 'out\pcsx2gs') --config Release --target pcsx2gs --parallel; Check 'building pcsx2gs'
    cmake --build (Join-Path $repo 'out\kzbridge') --config Release --parallel; Check 'building kzbridge'
    cmake --build (Join-Path $repo 'out\tools') --config Release --target ps2_recomp --parallel; Check 'building ps2_recomp'
    $lb = Join-Path $repo 'out\launcher'
    if (-not (Test-Path (Join-Path $lb 'CMakeCache.txt'))) { cmake -S (Join-Path $repo 'launcher') -B $lb -A x64 | Out-Null; Check 'configuring the launcher' }
    cmake --build $lb --config Release --parallel; Check 'building the launcher'
}
Need (Join-Path $gsDir 'pcsx2gs.dll') | Out-Null
Need (Join-Path $kzbDir 'kzbridge.dll') | Out-Null
Need $recomp | Out-Null
$launcher = Need (Join-Path $repo 'out\launcher\Release\DoC Recomp.exe')

# Microsoft's C++ runtime (Visual Studio's redistributable folder; app-local copies are allowed by its licence).
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & (Need $vswhere) -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$crt = Get-ChildItem (Join-Path $vs 'VC\Redist\MSVC\*\x64\Microsoft.VC*.CRT') -Directory -ErrorAction SilentlyContinue |
    Sort-Object FullName -Descending | Select-Object -First 1
if (-not $crt) { throw "Microsoft's C++ runtime DLLs not found under $vs\VC\Redist\MSVC" }

# --- 2. Start clean ---------------------------------------------------------------------------------------------------
if (Test-Path $out) { Remove-Item -Recurse -Force $out }
New-Item -ItemType Directory -Force $out | Out-Null
Write-Host "=== Filling $out"

$bin = Join-Path $out 'prebuilt\bin'
Copy-One $recomp $bin
Copy-One (Join-Path $kzbDir 'kzbridge.dll') $bin
Copy-One (Join-Path $kzbDir 'kzbridge.lib') $bin
foreach ($dll in 'msvcp140.dll', 'vcruntime140.dll', 'vcruntime140_1.dll') { Copy-One (Join-Path $crt.FullName $dll) $bin }
$gsOut = Join-Path $out 'prebuilt\pcsx2gs'
Copy-One (Join-Path $gsDir 'pcsx2gs.dll') $gsOut
Copy-Tree (Need (Join-Path $gsDir 'resources')) (Join-Path $gsOut 'resources')
Copy-Tree (Need (Join-Path $gsDir 'shadercache_pcsx2')) (Join-Path $gsOut 'shadercache_pcsx2')

# --- 3. The build files -----------------------------------------------------------------------------------------------
$src = Join-Path $out 'src'
Copy-One (Join-Path $repo 'CMakeLists.txt') $src
Copy-Tree (Join-Path $repo 'cmake') (Join-Path $src 'cmake')
# doc.analyzed.toml is a local analysis file (git-ignored), not part of the build.
Copy-Tree (Join-Path $repo 'config') (Join-Path $src 'config') @() @('doc.analyzed.toml')
Copy-Tree (Join-Path $repo 'runtime') (Join-Path $src 'runtime')
foreach ($py in 'find_functions.py', 'recomp_overlays.py') { Copy-One (Join-Path $repo "tools\$py") (Join-Path $src 'tools') }
Copy-Tree (Join-Path $repo 'assets\input-prompts') (Join-Path $src 'assets\input-prompts')
Copy-One (Join-Path $repo 'assets\branding\app_icon.ico') (Join-Path $src 'assets\branding')
# Stop 77: the Steam library art (our own, assets\branding\src\gen_steam.py), copied into Steam's grid folder by
# DoC Recomp.exe --add-to-steam.
foreach ($art in 'steam_cover_600x900', 'steam_capsule_920x430', 'steam_hero_1920x620', 'steam_logo_1280x400') {
    Copy-One (Join-Path $repo "assets\branding\$art.png") (Join-Path $out 'steam')
}
Copy-Tree (Join-Path $repo 'external\kzvu') (Join-Path $src 'external\kzvu')
Copy-Tree (Join-Path $repo 'external\kzipu') (Join-Path $src 'external\kzipu')

# PS2Recomp at its pinned commit with every patch applied, in a scratch worktree (make_patch.ps1 does the same), so
# local edits in external\PS2Recomp never reach a release. The game build then finds no patches\ folder and needs no git.
$ps2 = Join-Path $repo 'external\PS2Recomp'
$wt = Join-Path $repo 'out\payload-ps2recomp'
if (Test-Path $wt) { git -C $ps2 worktree remove --force $wt 2>$null | Out-Null; Remove-Item -Recurse -Force $wt -ErrorAction SilentlyContinue }
git -C $ps2 worktree prune
git -C $ps2 -c core.autocrlf=false worktree add --detach $wt HEAD 2>&1 | Out-Null
Check 'creating the PS2Recomp worktree'
try {
    $patches = @(Get-ChildItem (Join-Path $repo 'patches\ps2recomp\*.patch') | Sort-Object Name)
    foreach ($p in $patches) {
        git -C $wt apply --whitespace=nowarn $p.FullName 2>&1 | Out-Null
        Check "applying $($p.Name)"
    }
    $ps2Commit = (git -C $wt rev-parse HEAD).Trim()
    # Stop 78: its analyzer, tests, editor and PS Vita parts are not in the build (the recompiler is prebuilt).
    Copy-Tree $wt (Join-Path $src 'external\PS2Recomp') @('.github', "$wt\android", "$wt\vita", "$wt\ps2xAnalyzer",
        "$wt\ps2xRecomp", "$wt\ps2xStudio", "$wt\ps2xTest", "$wt\ps2xRuntime\vita")
}
finally {
    git -C $ps2 worktree remove --force $wt 2>$null | Out-Null
    git -C $ps2 worktree prune
}
Remove-Item -Force (Join-Path $src 'external\PS2Recomp\.git') -ErrorAction SilentlyContinue
Write-Host "PS2Recomp $ps2Commit with $($patches.Count) patches"

# --- 4. Library sources and the FFmpeg package (from the developer game build's downloads) -----------------------------
$deps = Join-Path $out 'deps'
$fc = Join-Path $repo 'out\game\_deps'
# Only what the game build compiles; examples, project files and prebuilt tools stay out.
Copy-Tree (Need "$fc\raylib-src") (Join-Path $deps 'raylib') @('examples', 'projects', 'parser', 'logo')
# Stop 78: of the FFmpeg package only what the game links and loads: the five libraries and the DLLs those import
# (llvm-readobj --coff-imports), without its filters, devices, SDL2, OpenEXR, FreeType, HarfBuzz and programs. Stored
# without compression in the zip, so the installer's own (better) compression gets at it.
$ff = Need (Join-Path $repo 'out\game\ThirdParty\ffmpeg-prefix\src\ffmpeg_external')
$ffOut = Join-Path $repo 'out\payload-ffmpeg'
if (Test-Path $ffOut) { Remove-Item -Recurse -Force $ffOut }
$ffTop = Join-Path $ffOut 'ffmpeg'
foreach ($n in 'avcodec-61.dll', 'avformat-61.dll', 'avutil-59.dll', 'swresample-5.dll', 'swscale-8.dll', 'avcodec.lib',
    'avformat.lib', 'avutil.lib', 'swresample.lib', 'swscale.lib', 'libwebp.dll', 'libwebpmux.dll', 'libsharpyuv.dll',
    'jxl.dll', 'jxl_cms.dll', 'jxl_threads.dll', 'brotlicommon.dll', 'brotlidec.dll', 'brotlienc.dll', 'zlib1.dll') {
    Copy-One "$ff\bin\$n" (Join-Path $ffTop 'bin')
}
foreach ($n in 'libavcodec', 'libavformat', 'libavutil', 'libswresample', 'libswscale') { Copy-Tree (Need "$ff\include\$n") (Join-Path $ffTop "include\$n") }
Add-Type -AssemblyName System.IO.Compression.FileSystem, System.IO.Compression
$zip = [IO.Compression.ZipFile]::Open((Join-Path $deps $ffmpegZip), [IO.Compression.ZipArchiveMode]::Create)
try {
    foreach ($i in Get-ChildItem $ffOut -Recurse -File | Sort-Object Extension, FullName) {
        $rel = $i.FullName.Substring($ffOut.Length + 1) -replace '\\', '/'
        [void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, $i.FullName, $rel, [IO.Compression.CompressionLevel]::NoCompression)
    }
}
finally { $zip.Dispose() }
Remove-Item -Recurse -Force $ffOut

# --- 5. Licences --------------------------------------------------------------------------------------------------------
Copy-One $launcher $out
Copy-One (Join-Path $repo 'LICENSE') $out
Copy-One (Join-Path $repo 'installer\THIRD_PARTY.txt') $out
$lic = Join-Path $out 'licenses'
Copy-One (Join-Path $repo 'LICENSE') $lic 'DoC-Recomp-GPL-3.0.txt'
Copy-One (Join-Path $ps2 'LICENSE') $lic 'PS2Recomp-GPL-3.0.txt'
Copy-One (Join-Path $repo 'external\kzvu\LICENSE') $lic 'kzvu-KillzoneRecomp.txt'
Copy-One (Join-Path $repo 'external\kzipu\LICENSE') $lic 'kzipu-KillzoneRecomp.txt'
$fixer = Join-Path $repo 'out\deps\fixer'
Copy-One "$fixer\LICENSE" $lic 'PS2Recomp-Fixer-GPL-3.0.txt'
Copy-One "$fixer\THIRD_PARTY.md" $lic 'PS2Recomp-Fixer-THIRD_PARTY.md'
Copy-One "$fixer\docs\licenses\AC5-Recomp-APACHE-2.0.txt" $lic 'AC5-Recomp-Apache-2.0.txt'
Copy-One "$fixer\third_party\src\pcsx2gs\pcsx2\COPYING.GPLv3" $lic 'PCSX2-GPL-3.0.txt'
Copy-One "$fixer\third_party\src\pcsx2gs\directx-headers\LICENSE" $lic 'DirectX-Headers-MIT.txt'
# The libraries inside pcsx2gs.dll (PS2Recomp-Fixer's THIRD_PARTY.md lists them), from PCSX2's own 3rdparty folder.
$p3 = Join-Path $repo 'out\deps\pcsx2\3rdparty'
Copy-One "$p3\fmt\LICENSE" $lic 'fmt-MIT.txt'
Copy-One "$p3\imgui\LICENSE.txt" $lic 'imgui-in-pcsx2gs-MIT.txt'
Copy-One "$p3\cpuinfo\LICENSE" $lic 'cpuinfo-BSD-2-Clause.txt'
Copy-One "$p3\d3d12memalloc\LICENSE.txt" $lic 'D3D12MemoryAllocator-MIT.txt'
Copy-One "$p3\xbyak\xbyak\COPYRIGHT" $lic 'xbyak-BSD-3-Clause.txt'
Copy-One "$p3\fast_float\LICENSE-MIT" $lic 'fast_float-MIT.txt'
Copy-One "$p3\winwil\LICENSE" $lic 'WIL-MIT.txt'
Copy-One (Join-Path $gsDir 'resources\fonts\Roboto-Regular-copyright') $lic 'Roboto-Apache-2.0.txt'
# The recompiler's libraries (linked into ps2_recomp.exe).
$td = Join-Path $repo 'out\tools\_deps'
Copy-One "$td\elfio-src\LICENSE.txt" $lic 'ELFIO-MIT.txt'
Copy-One "$td\fmt-src\LICENSE" $lic 'fmt-in-recompiler-MIT.txt'
Copy-One "$td\rabbitizer-src\LICENSE" $lic 'rabbitizer-MIT.txt'
Copy-One "$td\toml11-src\LICENSE" $lic 'toml11-MIT.txt'
Copy-One "$td\libdwarf-src\COPYING" $lic 'libdwarf-COPYING.txt'
# The game exe's libraries, and the FFmpeg package's DLLs.
Copy-One "$fc\raylib-src\LICENSE" $lic 'raylib-Zlib.txt'
Copy-One (Join-Path $repo 'assets\input-prompts\License.txt') $lic 'Kenney-Input-Prompts-CC0.txt'
Copy-Tree (Join-Path $repo 'installer\licenses') $lic

# --- 6. Manifest, and the no-game-data check ----------------------------------------------------------------------------
$commit = (git -C $repo rev-parse --short HEAD).Trim()
$dirty = if (git -C $repo status --porcelain) { ' (with uncommitted changes)' } else { '' }
$version = [IO.File]::ReadAllText((Join-Path $repo 'VERSION')).Trim()
$lines = @(
    "version $version", # read by the game (runtime\doc_version.h): the settings window's title, bug reports
    "DoC Recomp release payload, made $(Get-Date -Format 'yyyy-MM-dd HH:mm') by scripts\make_payload.ps1",
    "doc-recomp $commit$dirty",
    "PS2Recomp $ps2Commit + $($patches.Count) patches (last: $($patches[-1].Name))",
    "PS2Recomp-Fixer (pcsx2gs.dll) $((git -C $fixer rev-parse HEAD).Trim())",
    "Microsoft C++ runtime $(Split-Path -Leaf (Split-Path -Parent (Split-Path -Parent $crt.FullName)))",
    '',
    'SHA-256:'
)
foreach ($f in Get-ChildItem (Join-Path $out 'prebuilt'), $deps -Recurse -File -Include *.exe, *.dll, *.lib, *.zip) {
    $rel = $f.FullName.Substring($out.Length + 1)
    $lines += "$((Get-FileHash $f.FullName -Algorithm SHA256).Hash.ToLower())  $rel"
}
[IO.File]::WriteAllText((Join-Path $out 'payload.txt'), (($lines -join "`r`n") + "`r`n"))

$bad = @(Get-ChildItem $out -Recurse -Force | Where-Object {
    ($_.PSIsContainer -and $_.Name -in 'generated', 'generated_overlays', 'game') -or
    (-not $_.PSIsContainer -and ($_.Name -match '^(S[CL][UEP][SM]|SCAJ)_\d' -or $_.Name -eq 'SYSTEM.CNF' -or $_.Extension -in '.iso', '.irx', '.elf'))
})
if ($bad.Count) { $bad | ForEach-Object { Write-Host "NOT ALLOWED in a payload: $($_.FullName)" -ForegroundColor Red }; throw 'game data in the payload' }

$files = @(Get-ChildItem $out -Recurse -File)
$mb = [math]::Round(($files | Measure-Object Length -Sum).Sum / 1MB, 1)
Write-Host "Payload ready: $($files.Count) files, $mb MB in $out" -ForegroundColor Green
