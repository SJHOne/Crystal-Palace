@echo off
rem Builds, tests and packs the plugin here, then puts it on GitHub as a draft release. See Make release.ps1.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0Make release.ps1" %*
set "result=%errorlevel%"
pause
exit /b %result%
