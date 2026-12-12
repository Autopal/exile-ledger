# Removes Exile Ledger for the current user.
#   -Data ask|keep|delete   what to do with the saved ledger
param([ValidateSet('ask', 'keep', 'delete')][string]$Data = 'ask')
$ErrorActionPreference = 'Stop'
$app = Join-Path $env:LOCALAPPDATA 'Programs\Exile Ledger'
$saved = Join-Path $env:LOCALAPPDATA 'ExileLedger'
Set-Location $env:TEMP

if (Get-Process deno -ErrorAction SilentlyContinue | Where-Object { $_.Path -like "$app\*" }) {
  Read-Host 'Exile Ledger is running. Close its window, then press Enter' | Out-Null
}
foreach ($f in 'Programs', 'Desktop') {
  Remove-Item (Join-Path ([Environment]::GetFolderPath($f)) 'Exile Ledger.lnk') -ErrorAction SilentlyContinue
}
if (Test-Path (Join-Path $app 'windows\exile-ledger.cmd')) { Remove-Item $app -Recurse -Force }
Remove-Item 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\ExileLedger' -Recurse -ErrorAction SilentlyContinue
Remove-Item (Join-Path $saved 'cache') -Recurse -Force -ErrorAction SilentlyContinue
if ($Data -eq 'ask' -and (Test-Path $saved)) {
  $Data = if ((Read-Host 'Delete your saved ledger and build too? [y/N]') -match '^\s*y') { 'delete' } else { 'keep' }
}
if ($Data -eq 'delete') { Remove-Item $saved -Recurse -Force -ErrorAction SilentlyContinue }
Write-Host 'Exile Ledger has been removed.'
