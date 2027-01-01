@echo off
powershell.exe -NoProfile -File "%~dp0menu-banner.ps1" || exit /b 1
rc /nologo menu-banner.rc || exit /b 1
