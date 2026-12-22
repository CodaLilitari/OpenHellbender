@echo off
rem Double-click to set up the 64-bit program, on SDL3: see tools\setup.ps1.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\setup.ps1" -X64 %*
