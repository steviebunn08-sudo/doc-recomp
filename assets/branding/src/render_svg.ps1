# Renders an SVG in this folder to a PNG of its own size with Edge in headless mode (Windows has no rsvg-convert).
# Transparent where the SVG has no background. Usage: src\render_svg.ps1 steam_cover_600x900.svg  (from assets\branding)
param([Parameter(Mandatory)][string]$Svg)
$edge = @("${env:ProgramFiles(x86)}\Microsoft\Edge\Application\msedge.exe", "$env:ProgramFiles\Microsoft\Edge\Application\msedge.exe") |
    Where-Object { Test-Path $_ } | Select-Object -First 1
$path = (Resolve-Path $Svg).Path
if ((Get-Content $path -Raw) -notmatch 'width="(\d+)" height="(\d+)"') { throw "no width/height in $Svg" }
$w = $Matches[1]; $h = $Matches[2]
$png = [IO.Path]::ChangeExtension($path, '.png')
$profile = Join-Path $env:TEMP 'doc-recomp-svg-render'
& $edge --headless=new --disable-gpu --hide-scrollbars --allow-file-access-from-files --user-data-dir="$profile" `
    --window-size="$w,$h" --default-background-color=00000000 --screenshot="$png" ("file:///" + ($path -replace '\\', '/')) 2>$null | Out-Null
for ($i = 0; $i -lt 50 -and -not (Test-Path $png); $i++) { Start-Sleep -Milliseconds 200 }
Get-Item $png | Select-Object Name, Length
