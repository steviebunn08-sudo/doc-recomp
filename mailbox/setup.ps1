# Puts the log mailbox on your Cloudflare account. Run it yourself in a PowerShell window, see README.md:
#   powershell -ExecutionPolicy Bypass -File C:\dev\doc-recomp\mailbox\setup.ps1
# It can be run again: an update of worker.js goes out the same way, and the logs stay.
# It uses Cloudflare's own tool, wrangler, which npx downloads (Node.js is needed). No password or token is stored here:
# you sign in on Cloudflare's page, and wrangler keeps the sign-in in your user folder.
$ErrorActionPreference = 'Continue'
$env:WRANGLER_SEND_METRICS = 'false'
Set-Location $PSScriptRoot
function Wrangler { & npx.cmd --yes wrangler@4 @args; if ($LASTEXITCODE -ne 0) { throw "wrangler $($args[0]) did not work (see above)" } }

Write-Host "`n1. Signing in: Cloudflare's page opens in your browser. Press Allow there." -ForegroundColor Yellow
Wrangler login

$config = Join-Path $PSScriptRoot 'wrangler.local.toml'
if (-not (Test-Path $config)) {
    Write-Host "`n2. Making the database" -ForegroundColor Yellow
    $list = (& npx.cmd --yes wrangler@4 d1 list --json) -join "`n"
    if ($LASTEXITCODE -ne 0) { throw 'could not list the databases' }
    $db = ($list.Substring($list.IndexOf('[')) | ConvertFrom-Json) | Where-Object { $_.name -eq 'doc-logs' } | Select-Object -First 1
    if ($db) { $id = $db.uuid }
    else {
        $made = (& npx.cmd --yes wrangler@4 d1 create doc-logs) -join "`n"
        if ($made -notmatch '[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}') { throw "no database number in:`n$made" }
        $id = $Matches[0]
    }
    $text = [IO.File]::ReadAllText((Join-Path $PSScriptRoot 'wrangler.toml')).Replace('DATABASE_ID', $id)
    [IO.File]::WriteAllText($config, $text)
}

Write-Host "`n3. Putting the mailbox online. If it asks for a workers.dev name, do not use your own name or email:" -ForegroundColor Yellow
Write-Host "   it is public. For example: armored-wheels-ps2" -ForegroundColor Yellow
Wrangler deploy --config wrangler.local.toml

Write-Host "`n4. Your password for reading the logs: at least 20 characters, for example five random words." -ForegroundColor Yellow
Write-Host "   Keep it in your password manager. Press Enter without typing to keep the one you have." -ForegroundColor Yellow
$first = Read-Host '   Password' -AsSecureString
if ($first.Length -gt 0) {
    if ($first.Length -lt 20) { throw 'that is shorter than 20 characters: run this again' }
    $plain = [Runtime.InteropServices.Marshal]::PtrToStringAuto([Runtime.InteropServices.Marshal]::SecureStringToBSTR($first))
    $plain | & npx.cmd --yes wrangler@4 secret put READ_KEY --config wrangler.local.toml
    $plain = $null
    if ($LASTEXITCODE -ne 0) { throw 'the password was not stored' }
}
Write-Host "`nDone. The address above that ends in .workers.dev is the mailbox: open it and type your password." -ForegroundColor Green
