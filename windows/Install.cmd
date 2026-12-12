@echo off
setlocal
if not exist "%~dp0app\windows\install.ps1" (
  echo Some files are missing. Right-click the zip, choose "Extract all", then run Install from the new folder.
  pause
  exit /b 1
)
powershell -NoLogo -NoProfile -ExecutionPolicy Bypass -File "%~dp0app\windows\install.ps1" %*
if errorlevel 1 pause
