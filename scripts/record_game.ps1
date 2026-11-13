# Records the game window to a video while the game runs (playtests), so the session can look at it afterwards.
#
#   powershell -ExecutionPolicy Bypass -File scripts\record_game.ps1 -Out out\s40\play.mkv [-Fps 60] [-Seconds 0]
#
# Starts once doc_recomp.exe has a window (waits up to -WaitSeconds), records only the window's client area (nothing
# else on the screen) with Windows' desktop duplication (ffmpeg ddagrab) and the NVIDIA encoder (hevc_nvenc, almost no
# CPU), and stops when the game exits (or after -Seconds, if given). Matroska (.mkv) survives an unclean stop.
# Next to the video: <name>.json with the start time, the game's start time (so video time = log time - offset), the
# captured rectangle and the monitor. The window should not be moved or resized while recording: the rectangle is
# taken once at the start. ffmpeg is the one the build already downloaded (out\game\ThirdParty\...\ffmpeg.exe).
# Read the video with tools\video_tools.py (frames at given times, repeated-frame / stutter report).
param(
    [Parameter(Mandatory = $true)][string]$Out,
    [int]$Fps = 60,
    [int]$Seconds = 0,
    [int]$WaitSeconds = 120,
    [int]$Quality = 28,
    [string]$ProcessName = 'doc_recomp',
    [switch]$NoTopmost
)
$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
$ffmpeg = Join-Path $repo 'out\game\ThirdParty\ffmpeg-prefix\src\ffmpeg_external\bin\ffmpeg.exe'
if (-not (Test-Path $ffmpeg)) { throw "ffmpeg not found at $ffmpeg (configure the game build first)" }
if (-not [IO.Path]::IsPathRooted($Out)) { $Out = Join-Path (Get-Location).Path $Out }
$Out = [IO.Path]::GetFullPath($Out)
New-Item -ItemType Directory -Force (Split-Path $Out) | Out-Null

Add-Type @'
using System;
using System.Runtime.InteropServices;
public static class RecWin {
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
    [StructLayout(LayoutKind.Sequential)] public struct POINT { public int X, Y; }
    [StructLayout(LayoutKind.Sequential)] public struct MONITORINFO { public int cbSize; public RECT rcMonitor; public RECT rcWork; public uint dwFlags; }
    [DllImport("user32.dll")] public static extern bool SetProcessDpiAwarenessContext(IntPtr v);
    [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr h, ref POINT p);
    [DllImport("user32.dll")] public static extern IntPtr MonitorFromWindow(IntPtr h, uint flags);
    [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h, IntPtr after, int x, int y, int cx, int cy, uint f);
    [DllImport("user32.dll")] public static extern bool GetMonitorInfo(IntPtr m, ref MONITORINFO i);
}
'@
[void][RecWin]::SetProcessDpiAwarenessContext([IntPtr]-4) # per-monitor v2: physical pixels, as ddagrab sees them

$deadline = (Get-Date).AddSeconds($WaitSeconds)
$proc = $null
while ((Get-Date) -lt $deadline) {
    $proc = Get-Process $ProcessName -ErrorAction SilentlyContinue | Where-Object { $_.MainWindowHandle -ne 0 } | Select-Object -First 1
    if ($proc) { break }
    Start-Sleep -Milliseconds 500
}
if (-not $proc) { throw "no $ProcessName window within $WaitSeconds s" }
Start-Sleep -Seconds 2 # let the GS settle the window size
$h = $proc.MainWindowHandle
$rc = New-Object RecWin+RECT; [void][RecWin]::GetClientRect($h, [ref]$rc)
$pt = New-Object RecWin+POINT; [void][RecWin]::ClientToScreen($h, [ref]$pt)
$mi = New-Object RecWin+MONITORINFO; $mi.cbSize = [Runtime.InteropServices.Marshal]::SizeOf($mi)
[void][RecWin]::GetMonitorInfo([RecWin]::MonitorFromWindow($h, 2), [ref]$mi)
$monW = $mi.rcMonitor.R - $mi.rcMonitor.L; $monH = $mi.rcMonitor.B - $mi.rcMonitor.T
$primary = ($mi.dwFlags -band 1) -ne 0

# Only ddagrab output 0 is recorded: the playtester's main 1440p display (the primary monitor; output 1 is a TV).
$idx = 0
if (-not $primary) { throw "the game window is not on the main display (monitor 0); move it there and run again" }

$x = [Math]::Max(0, $pt.X - $mi.rcMonitor.L); $y = [Math]::Max(0, $pt.Y - $mi.rcMonitor.T)
$w = [Math]::Min($rc.R - $rc.L, $monW - $x); $hgt = [Math]::Min($rc.B - $rc.T, $monH - $y)
$w -= $w % 2; $hgt -= $hgt % 2
if ($w -lt 64 -or $hgt -lt 64) { throw "window client area too small or off screen (${w}x${hgt}); is it minimised?" }

$side = [IO.Path]::ChangeExtension($Out, '.json')
$start = Get-Date
@{ video = $Out; recording_start = $start.ToString('o'); game_start = $proc.StartTime.ToString('o');
   offset_s = [Math]::Round(($start - $proc.StartTime).TotalSeconds, 2); fps = $Fps; output_idx = $idx;
   rect = @{ x = $x; y = $y; w = $w; h = $hgt }; monitor = "${monW}x${monH}" } | ConvertTo-Json | Set-Content $side
"recording output $idx at $x,$y ${w}x${hgt}, $Fps fps -> $Out (video 0 s = game +$([Math]::Round(($start - $proc.StartTime).TotalSeconds,1)) s)"

$psi = New-Object Diagnostics.ProcessStartInfo $ffmpeg
$ffArgs = @('-hide_banner', '-loglevel', 'error', '-f', 'lavfi', '-i',
    "ddagrab=output_idx=${idx}:framerate=${Fps}:draw_mouse=0:offset_x=${x}:offset_y=${y}:video_size=${w}x${hgt}",
    '-c:v', 'hevc_nvenc', '-preset', 'p4', '-rc', 'vbr', '-cq', "$Quality", '-b:v', '0', '-y', "`"$Out`"")
$psi.Arguments = $ffArgs -join ' '
$psi.UseShellExecute = $false; $psi.RedirectStandardInput = $true; $psi.CreateNoWindow = $true
$psi.RedirectStandardError = $true
$ff = [Diagnostics.Process]::Start($psi)
$errTask = $ff.StandardError.ReadToEndAsync()
# The capture is a screen region: whatever is in front of the game there is what gets recorded. So the game window is
# made always-on-top while recording (it stays visible over other windows, e.g. a chat being typed in; -NoTopmost
# leaves it as it is). <name>.cover.txt lists the video seconds when the game window was not the foreground window
# (with always-on-top those are still the game's pictures, without it they may show other windows).
if (-not $NoTopmost) { [void][RecWin]::SetWindowPos($h, [IntPtr](-1), 0, 0, 0, 0, 0x0013) } # HWND_TOPMOST, no move/size/activate
$coverFile = [IO.Path]::ChangeExtension($Out, '.cover.txt')
"video seconds when the game window was not in front" | Set-Content $coverFile
$covered = $false
while (-not $proc.HasExited -and -not $ff.HasExited) {
    $t = ((Get-Date) - $start).TotalSeconds
    if ($Seconds -gt 0 -and $t -ge $Seconds) { break }
    $nowCovered = [RecWin]::GetForegroundWindow() -ne $h
    if ($nowCovered -ne $covered) { "{0,8:F1} {1}" -f $t, ($(if ($nowCovered) { 'not in front' } else { 'in front' })) | Add-Content $coverFile; $covered = $nowCovered }
    Start-Sleep -Milliseconds 500
}
if (-not $ff.HasExited) { $ff.StandardInput.Write('q'); $ff.StandardInput.Flush(); [void]$ff.WaitForExit(15000) }
if (-not $ff.HasExited) { $ff.Kill() }
$err = $errTask.Result
if ($err) { "ffmpeg said: $err" }
$len = [Math]::Round(((Get-Date) - $start).TotalSeconds)
"stopped after $len s; $([Math]::Round((Get-Item $Out).Length / 1MB)) MB"
