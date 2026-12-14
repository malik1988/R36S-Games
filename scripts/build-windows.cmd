@echo off
setlocal
chcp 65001 >nul

rem Prefer PowerShell 7 (pwsh), fall back to Windows PowerShell.
where pwsh >nul 2>&1
if errorlevel 1 (set "PS=powershell") else (set "PS=pwsh")

"%PS%" -NoProfile -ExecutionPolicy Bypass -File "%~dp0build-windows.ps1" %*
set "RC=%ERRORLEVEL%"

rem Keep the window open on double-click (no arguments) or on failure.
if "%~1"=="" pause
if not "%RC%"=="0" if not "%~1"=="" pause
exit /b %RC%
