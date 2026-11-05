# Makes one PS2Recomp patch from the working tree, verifies it, and registers it.
#
#   powershell -ExecutionPolicy Bypass -File scripts\make_patch.ps1 -Name 0046-foo.patch -Header header.txt -Files a.cpp,b.cpp
#
# -Files are paths inside external/PS2Recomp (forward slashes). The patch is the difference between the working tree and
# a clean checkout with every patch in external/PS2Recomp/.applied-patches applied, limited to -Files. It refuses an empty
# diff (a repeated run once wrote header-only patches 0041-0043), refuses a name that is already in the chain, checks
# that the chain plus the new patch reproduces the working tree exactly for those files, then appends the name to
# .applied-patches and copies the patch to the toolkit (if ..\ps2-recomp-toolkit exists).
param(
    [Parameter(Mandatory = $true)][string]$Name,
    [Parameter(Mandatory = $true)][string]$Header,
    [Parameter(Mandatory = $true)][string[]]$Files
)
# 'Continue': Windows PowerShell 5.1 turns git's progress text on stderr into a terminating error under 'Stop'.
# Failures are checked through $LASTEXITCODE and thrown explicitly instead.
$ErrorActionPreference = 'Continue'
# powershell -File passes "a,b" as one string: split it here.
$Files = @($Files | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ -ne '' })
$repo = Split-Path -Parent $PSScriptRoot
$ps2 = Join-Path $repo 'external\PS2Recomp'
$patchDir = Join-Path $repo 'patches\ps2recomp'
$chainFile = Join-Path $ps2 '.applied-patches'
$chain = @(Get-Content $chainFile | Where-Object { $_.Trim() -ne '' })
if ($chain -contains $Name) { throw "$Name is already in .applied-patches" }
$headerText = [IO.File]::ReadAllText((Resolve-Path $Header)).Replace("`r`n", "`n").TrimEnd() + "`n`n"

$wt = Join-Path $repo 'out\patchcheck'
if (Test-Path $wt) { git -C $ps2 worktree remove --force $wt 2>$null | Out-Null; Remove-Item -Recurse -Force $wt -ErrorAction SilentlyContinue }
git -C $ps2 worktree prune
git -C $ps2 worktree add --detach $wt HEAD 2>&1 | Out-Null
if ($LASTEXITCODE -ne 0) { throw "could not create the check worktree at $wt" }
try {
    foreach ($p in $chain) {
        git -C $wt apply --whitespace=nowarn (Join-Path $patchDir $p) 2>&1 | Out-Null
        if ($LASTEXITCODE -ne 0) { throw "chain patch does not apply: $p" }
    }
    git -C $wt add -A 2>&1 | Out-Null
    foreach ($f in $Files) {
        $src = Join-Path $ps2 $f
        $dst = Join-Path $wt $f
        New-Item -ItemType Directory -Force (Split-Path $dst) | Out-Null
        Copy-Item $src $dst -Force
    }
    git -C $wt add -N -- $Files 2>&1 | Out-Null
    $diff = @(git -C $wt -c core.autocrlf=false diff -- $Files)
    if ($diff.Count -eq 0) { throw "empty diff for $($Files -join ', '): nothing to patch (already in the chain?)" }
    $out = Join-Path $patchDir $Name
    [IO.File]::WriteAllText($out, $headerText + (($diff -join "`n") + "`n"))
    "wrote $Name ($($diff.Count) diff lines)"

    git -C $wt reset -q 2>&1 | Out-Null
    git -C $wt checkout -- . 2>&1 | Out-Null
    git -C $wt clean -fdq 2>&1 | Out-Null
    foreach ($p in $chain + $Name) {
        git -C $wt apply --whitespace=nowarn (Join-Path $patchDir $p) 2>&1 | Out-Null
        if ($LASTEXITCODE -ne 0) { throw "does not apply on a fresh chain: $p" }
    }
    $bad = 0
    foreach ($f in $Files) {
        if ((Get-FileHash (Join-Path $ps2 $f)).Hash -ne (Get-FileHash (Join-Path $wt $f)).Hash) { "MISMATCH $f"; $bad++ }
    }
    if ($bad -ne 0) { throw "verification failed ($bad files)" }
    "verified: chain + $Name reproduces the working tree"
}
finally {
    git -C $ps2 worktree remove --force $wt 2>$null | Out-Null
    git -C $ps2 worktree prune
}
Add-Content -Path $chainFile -Value $Name
$toolkit = Join-Path (Split-Path -Parent $repo) 'ps2-recomp-toolkit\patches\ps2recomp'
if (Test-Path $toolkit) { Copy-Item (Join-Path $patchDir $Name) $toolkit -Force; "copied to the toolkit" }
"registered $Name"
