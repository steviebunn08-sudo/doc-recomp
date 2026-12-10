# Installer plan, step 3b (stop 78): ONE zip to set the port up on another PC of the person who made it, with no
# internet there: the installer, their own disc image, their HD texture pack and HD movies, the build tools the
# launcher would download, a set-up script and a short text.
#
# NEVER GIVE THIS ZIP TO ANYONE, and never put it in the repo, a release or a shared folder: it holds the game and a
# texture pack that is its creator's to sell. That is why it is only ever written into out\ (git-ignored) or a folder
# outside this repo.
#
#   powershell -ExecutionPolicy Bypass -File scripts\make_private_bundle.ps1 [-Out <folder>] [-NoMovies]
#
# The textures and movies come from the installed copy (the main one since stop 78), the disc from game\, the build
# tools from out\s76\dl.
#
# A clean memory card: no saves, no cache folder and no settings go in; the script checks the finished zip for them.

param(
    [string]$Out,
    [string]$Setup,
    [string]$Iso,
    [string]$Textures,
    [string]$Movies,
    [string]$Tools,
    [switch]$NoMovies
)
$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
function Need($path, $what) { if (-not $path -or -not (Test-Path $path)) { throw "$what not found: $path" }; return (Resolve-Path $path).Path }

if (-not $Out) { $Out = Join-Path $repo 'out\private-bundle' }
if (-not $Setup) { $Setup = (Get-ChildItem (Join-Path $repo 'out\installer\DoC-Recomp-Setup-*.exe') | Sort-Object LastWriteTime -Descending | Select-Object -First 1).FullName }
if (-not $Iso) { $Iso = (Get-ChildItem (Join-Path $repo 'game\*.iso') | Select-Object -First 1).FullName }
if (-not $Textures) { $Textures = Join-Path $env:LOCALAPPDATA 'Programs\DoC Recomp\textures\SLUS-21419' }
if (-not $Movies) { $Movies = Join-Path $env:LOCALAPPDATA 'Programs\DoC Recomp\movies_hd' }
if (-not $Tools) { $Tools = Join-Path $repo 'out\s76\dl' }

# Inside this repo, only out\ will do: everything else can end up in a commit.
$Out = [IO.Path]::GetFullPath($Out).TrimEnd('\')
$repoFull = [IO.Path]::GetFullPath($repo).TrimEnd('\')
$inRepo = ("$Out\").StartsWith("$repoFull\", [StringComparison]::OrdinalIgnoreCase)
if ($inRepo -and -not ("$Out\").StartsWith("$repoFull\out\", [StringComparison]::OrdinalIgnoreCase)) {
    throw "refusing $Out : inside the repo this zip may only go into out\ (it holds the game)"
}

$Setup = Need $Setup 'the installer (scripts\make_payload.ps1, then ISCC installer\doc-recomp.iss)'
$Iso = Need $Iso 'the disc image'
$Textures = Need $Textures 'the HD texture pack'
$Tools = Need $Tools 'the folder with the build tools'

# The archives the launcher asks for, with the SHA-256 it checks (read from its own table, so the two cannot differ).
$src = [IO.File]::ReadAllText((Join-Path $repo 'launcher\doc_launcher.cpp'))
$table = [regex]::Match($src, '(?s)const Tool kTools\[\] = \{(.*?)\n    \};').Groups[1].Value
$archives = @([regex]::Matches($table, 'L"([^"\\/]+\.(?:zip|tar\.gz))",\s*\r?\n\s*L"https'))
$hashes = @([regex]::Matches($table, '"([0-9a-f]{64})"'))
if ($archives.Count -ne 4 -or $hashes.Count -ne 4) { throw 'could not read the tool list from launcher\doc_launcher.cpp' }

# Everything that goes in: full path -> name in the zip.
$top = 'DoC Recomp private set-up'
$items = New-Object System.Collections.Generic.List[object]
function Add-Item1($from, $to) { $items.Add([pscustomobject]@{ From = $from; To = "$top/$($to -replace '\\', '/')" }) }
Add-Item1 $Setup "files\$(Split-Path -Leaf $Setup)"
Add-Item1 $Iso "files\disc\$(Split-Path -Leaf $Iso)"
for ($i = 0; $i -lt 4; ++$i) {
    $name = $archives[$i].Groups[1].Value
    $file = Need (Join-Path $Tools $name) "the build tool $name"
    if ((Get-FileHash $file -Algorithm SHA256).Hash.ToLower() -ne $hashes[$i].Groups[1].Value) { throw "$file is not the file the launcher expects (SHA-256)" }
    Add-Item1 $file "files\tools\$name"
}
foreach ($f in Get-ChildItem $Textures -Recurse -File -Force) {
    $rel = $f.FullName.Substring($Textures.Length + 1)
    if ($rel -like 'dumps\*') { continue } # textures saved while playing, not the pack
    Add-Item1 $f.FullName "files\textures\SLUS-21419\$rel"
}
if (-not $NoMovies -and (Test-Path $Movies)) {
    foreach ($f in Get-ChildItem $Movies -File | Where-Object { $_.Name -match '^movie_\d+\.(mkv|mp4|mov|webm|avi)$' }) { Add-Item1 $f.FullName "files\movies_hd\$($f.Name)" }
}
$texts = Join-Path $PSScriptRoot 'private_bundle'
foreach ($n in 'READ ME FIRST.txt', 'Set up DoC Recomp.cmd') { Add-Item1 (Need (Join-Path $texts $n) $n) $n }
Add-Item1 (Need (Join-Path $texts 'setup.ps1') 'setup.ps1') 'files\setup.ps1'

$bytes = ($items | ForEach-Object { (Get-Item -LiteralPath $_.From -Force).Length } | Measure-Object -Sum).Sum
New-Item -ItemType Directory -Force $Out | Out-Null
$free = (New-Object IO.DriveInfo ([IO.Path]::GetPathRoot($Out))).AvailableFreeSpace
if ($free -lt $bytes + 1GB) { throw "not enough free space for the zip: needs $([math]::Round($bytes / 1GB, 1)) GB" }
$zipPath = Join-Path $Out 'DoC-Recomp-PRIVATE-do-not-share.zip'
$part = "$zipPath.part"
if (Test-Path $part) { Remove-Item -Force $part }
Write-Host "Writing $($items.Count) files, $([math]::Round($bytes / 1GB, 2)) GB, into $zipPath"

# Stored, not compressed: disc, textures, movies and archives hardly shrink, and it is far quicker on both sides.
Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
$zip = [IO.Compression.ZipFile]::Open($part, [IO.Compression.ZipArchiveMode]::Create)
try { foreach ($i in $items) { [void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, $i.From, $i.To, [IO.Compression.CompressionLevel]::NoCompression) } }
finally { $zip.Dispose() }

# The check: every file in, at its full size, and no save, memory card or settings.
$zip = [IO.Compression.ZipFile]::OpenRead($part)
try {
    $inZip = @{}
    foreach ($e in $zip.Entries) { $inZip[$e.FullName] = $e.Length }
    foreach ($i in $items) {
        if ($inZip[$i.To] -ne (Get-Item -LiteralPath $i.From -Force).Length) { throw "in the zip, $($i.To) is missing or cut short" }
    }
    $bad = @($inZip.Keys | Where-Object { $_ -match '(^|/)(cache|mc0|mc1|reports|capture)(/|$)' -or $_ -match '(^|/)(settings\.ini|.*\.ps2|.*\.psu|BASLUS.*|last-run.*\.log)$' })
    if ($bad.Count) { throw "saves or settings in the zip: $($bad -join ', ')" }
    if ($inZip.Count -ne $items.Count) { throw "the zip holds $($inZip.Count) files, expected $($items.Count)" }
}
finally { $zip.Dispose() }
if (Test-Path $zipPath) { Remove-Item -Force $zipPath }
Rename-Item $part (Split-Path -Leaf $zipPath)
Write-Host "Done: $zipPath ($([math]::Round((Get-Item $zipPath).Length / 1GB, 2)) GB). No saves, no memory card, no settings inside. For your own PCs only." -ForegroundColor Green
