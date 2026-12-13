@echo off
setlocal DisableDelayedExpansion
chcp 65001 >nul
title Gmod-lilToon - Disable
"%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe" -NoLogo -NoProfile -ExecutionPolicy RemoteSigned -File "%~dp0manage.ps1" -Action Disable -Game "%~1"
set "result=%errorlevel%"
echo.
pause
exit /b %result%
