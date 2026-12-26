@echo off
setlocal
rem Source checkout only. The standalone Windows package needs no Python.
where py.exe >nul 2>&1
if errorlevel 1 (
    python.exe -B "%~dp0tools\setup_windows.py" %*
) else (
    py.exe -3 -B "%~dp0tools\setup_windows.py" %*
)
if not errorlevel 1 exit /b 0
echo.
echo To play without building, use OpenHellbender-Setup.exe from a Windows package.
echo For a source build see docs\install.md. The optional recomp uses Setup-Recompiled.cmd.
if "%~1"=="" pause
exit /b 1
