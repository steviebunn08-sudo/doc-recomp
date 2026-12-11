# Puts the log mailbox on your Cloudflare account. Run it yourself in a PowerShell window, see README.md:
#   powershell -ExecutionPolicy Bypass -File C:\dev\doc-recomp\mailbox\setup.ps1
# It can be run again: an update of worker.js goes out the same way, and the logs stay.
# It uses Cloudflare's own tool, wrangler, which npx downloads (Node.js is needed). No password or token is stored here:
# you sign in on Cloudflare's page, and wrangler keeps the sign-in in your user folder.
# Only the password (step 4), when the mailbox is already online: add -PasswordOnly.
param([switch]$PasswordOnly)
$ErrorActionPreference = 'Continue'
$env:WRANGLER_SEND_METRICS = 'false'
Set-Location $PSScriptRoot
function Wrangler { & npx.cmd --yes wrangler@4 @args; if ($LASTEXITCODE -ne 0) { throw "wrangler $($args[0]) did not work (see above)" } }

if (-not $PasswordOnly) {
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

}

Write-Host "`n4. Your password for reading the logs: at least 20 characters, for example five random words." -ForegroundColor Yellow
Write-Host "   Keep it in your password manager. Press Enter without typing to keep the one you have." -ForegroundColor Yellow
$plain = $null
while ($true) {
    $typed = Read-Host '   Password' -AsSecureString
    $plain = (New-Object Net.NetworkCredential('', $typed)).Password.Trim()
    if ($plain.Length -eq 0) { break }
    if ($plain.Length -lt 20) { Write-Host "   That has $($plain.Length) characters; it needs 20 or more. Try again." -ForegroundColor Red; continue }
    if ($plain -notmatch '^[\x20-\x7e]+$') { Write-Host '   Please use only plain letters, numbers, spaces and signs. Try again.' -ForegroundColor Red; continue }
    $again = (New-Object Net.NetworkCredential('', (Read-Host '   The same once more' -AsSecureString))).Password.Trim()
    if ($again -cne $plain) { Write-Host '   Those two are not the same. Try again.' -ForegroundColor Red; continue }
    break
}
if ($plain.Length -gt 0) {
    $plain | & npx.cmd --yes wrangler@4 secret put READ_KEY --config wrangler.local.toml
    if ($LASTEXITCODE -ne 0) { throw 'the password was not stored' }
    # Tries it on the mailbox itself; a new password needs a moment to arrive everywhere.
    $at = [regex]::Match([IO.File]::ReadAllText((Join-Path $PSScriptRoot '..\launcher\log_mailbox.h')), 'L"(https://[^"]+)"').Groups[1].Value
    if ($at) {
        [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
        $works = $false
        foreach ($try in 1..6) {
            Start-Sleep -Seconds 3
            try { $null = Invoke-WebRequest "$at/v1/admin/list" -Headers @{ Authorization = "Bearer $plain" } -UseBasicParsing; $works = $true; break } catch { }
        }
        if ($works) { Write-Host "`nThe password works. Read the logs at $at" -ForegroundColor Green }
        else { Write-Host "`nThe password is stored, but the mailbox did not accept it yet. Try it in your browser in a minute: $at" -ForegroundColor Red }
    }
    $plain = $again = $null
}
Write-Host "`nDone." -ForegroundColor Green
if (-not $PasswordOnly) { Write-Host 'The address above that ends in .workers.dev is the mailbox: open it and type your password.' -ForegroundColor Green }
