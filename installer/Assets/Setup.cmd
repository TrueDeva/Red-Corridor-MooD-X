@echo off
setlocal
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0scripts\Setup-Red-Corridor-MoodX.ps1" %*
set "RCMX_EXIT=%ERRORLEVEL%"
if not "%RCMX_EXIT%"=="0" pause
exit /b %RCMX_EXIT%
