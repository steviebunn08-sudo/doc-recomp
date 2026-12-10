# Run by "Set up DoC Recomp.cmd" in the private bundle (scripts\make_private_bundle.ps1): puts the disc image, the
# texture pack and the HD movies into the game's folder, then runs the installer with the build tools from the bundle,
# so nothing is downloaded. Files are moved when the bundle is on the same drive as the game's folder (nothing is
# there twice), copied otherwise (a USB stick keeps its files).
$ErrorActionPreference = 'Stop'
$files = $PSScriptRoot
$app = Join-Path $env:LOCALAPPDATA 'Programs\DoC Recomp'
$move = [IO.Path]::GetPathRoot($files) -eq [IO.Path]::GetPathRoot($app)

function Put($from, $toDir) {
    if (-not (Test-Path -LiteralPath $from)) { return }
    foreach ($f in Get-ChildItem -LiteralPath $from -Recurse -File -Force) {
        $to = Join-Path $toDir $f.FullName.Substring($from.Length + 1)
        New-Item -ItemType Directory -Force (Split-Path -Parent $to) | Out-Null
        if ($move) { Move-Item -LiteralPath $f.FullName -Destination $to -Force } else { Copy-Item -LiteralPath $f.FullName -Destination $to -Force }
    }
}

try {
    $setup = Get-ChildItem (Join-Path $files 'DoC-Recomp-Setup-*.exe') | Select-Object -First 1
    if (-not $setup) { throw 'The installer is not in the "files" folder. Unpack the whole zip first, then start this again.' }
    Write-Host ''
    Write-Host 'Putting your disc image, textures and movies in place. This can take a few minutes...'
    Put (Join-Path $files 'disc') (Join-Path $app 'disc')
    Put (Join-Path $files 'textures') (Join-Path $app 'textures')
    Put (Join-Path $files 'movies_hd') (Join-Path $app 'movies_hd')
    $iso = Get-ChildItem (Join-Path $app 'disc\*.iso') -ErrorAction SilentlyContinue | Select-Object -First 1
    if (-not $iso) { throw 'The disc image is missing. Unpack the whole zip first, then start this again.' }

    # The installer and the launcher find the disc here. An existing settings file (an earlier set-up) is left alone.
    $ini = Join-Path $app 'settings.ini'
    if (-not (Test-Path -LiteralPath $ini)) { [IO.File]::WriteAllText($ini, "iso=$($iso.FullName)`r`n", (New-Object Text.UTF8Encoding $false)) }

    # The launcher the installer starts looks here for the build tools before it downloads anything.
    $env:DOC_TOOLS_DOWNLOADS = Join-Path $files 'tools'
    Write-Host 'Starting the installer. Keep the folder it suggests; the disc is already filled in.'
    Start-Process -FilePath $setup.FullName -Wait
    Write-Host ''
    Write-Host 'The installer is done. If you left "Build the game now" ticked, the game is being built in its own window.'
    Write-Host 'Keep this unpacked folder until the game has started once; after that you can delete it.'
}
catch {
    Write-Host ''
    Write-Host "It did not work: $($_.Exception.Message)" -ForegroundColor Red
}
Write-Host ''
