# Installs Exile Ledger for the current user. Needs no administrator rights.
#   -Desktop yes|no   answer the desktop question in advance
#   -NoStart          don't start it afterwards
param([ValidateSet('ask', 'yes', 'no')][string]$Desktop = 'ask', [switch]$NoStart)
$ErrorActionPreference = 'Stop'
$from = Split-Path -Parent $PSScriptRoot
$to = Join-Path $env:LOCALAPPDATA 'Programs\Exile Ledger'
$start = Join-Path $to 'windows\exile-ledger.cmd'

function Yes($question) { (Read-Host "$question [Y/n]") -notmatch '^\s*n' }

Write-Host 'Exile Ledger'
if (Get-Process deno -ErrorAction SilentlyContinue | Where-Object { $_.Path -like "$to\*" }) {
  Write-Host 'Exile Ledger is running. Close its window, then run Install again.'
  exit 1
}

if ($from -ne $to) {
  if (Test-Path $to) {
    if (-not (Test-Path $start)) { throw "$to already exists and isn't Exile Ledger." }
    Remove-Item $to -Recurse -Force
  }
  New-Item $to -ItemType Directory -Force | Out-Null
  Copy-Item (Join-Path $from '*') $to -Recurse -Force
}
# Windows marks downloaded files and would ask about each one at every start.
Get-ChildItem $to -Recurse -File | Unblock-File
Write-Host "Installed in $to"

function Add-Shortcut($folder) {
  $s = (New-Object -ComObject WScript.Shell).CreateShortcut((Join-Path $folder 'Exile Ledger.lnk'))
  $s.TargetPath = $start
  $s.WorkingDirectory = $to
  $s.IconLocation = Join-Path $to 'windows\icon.ico'
  $s.Description = 'Path of Exile 2 price ledger'
  $s.WindowStyle = 7 # minimised
  $s.Save()
}
Add-Shortcut ([Environment]::GetFolderPath('Programs'))
Write-Host 'Added to the Start menu.'
if ($Desktop -eq 'yes' -or ($Desktop -eq 'ask' -and (Yes 'Put a shortcut on your desktop?'))) {
  Add-Shortcut ([Environment]::GetFolderPath('Desktop'))
}

# So it shows up under Settings > Apps, where it can be uninstalled.
$key = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\ExileLedger'
New-Item $key -Force | Out-Null
$remove = Join-Path $to 'windows\uninstall.ps1'
$version = [regex]::Match((Get-Content (Join-Path $to 'src\util.ts') -Raw), 'VERSION = "([^"]+)"').Groups[1].Value
@{
  DisplayName = 'Exile Ledger'; DisplayVersion = $version; InstallLocation = $to
  DisplayIcon = (Join-Path $to 'windows\icon.ico'); Publisher = 'Exile Ledger contributors'
  UninstallString = "powershell -NoLogo -NoProfile -ExecutionPolicy Bypass -File `"$remove`""
}.GetEnumerator() | ForEach-Object { Set-ItemProperty $key $_.Key $_.Value }
'NoModify', 'NoRepair' | ForEach-Object { Set-ItemProperty $key $_ 1 -Type DWord }

if (-not $NoStart -and (Yes 'Start it now?')) { Start-Process $start -WorkingDirectory $to -WindowStyle Minimized }
Write-Host 'Done. You can delete the folder you extracted.'
if ($Desktop -eq 'ask') { Read-Host 'Press Enter to close' | Out-Null }
