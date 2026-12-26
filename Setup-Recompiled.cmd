@echo off
rem 32-bit static recompilation (requires the original EXE): see tools\setup.ps1.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\setup.ps1" %*
