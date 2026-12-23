@echo off
rem Double-click to make the texture pack "hd" out of your own game's textures
rem (docs\textures.md). Run again after a stop, it goes on where it was.
setlocal
cd /d "%~dp0"
set "PY=py -3"
where py >nul 2>&1
if errorlevel 1 set "PY=python"
if /i "%~1"=="-Yes" goto go
echo This takes the textures out of your game and scales them up on your graphics
echo card, into textures\hd. The first time it downloads about 80 MB with pip: ncnn,
echo numpy and Pillow, for your user only, and the Real-ESRGAN model.
echo The pack takes about 1.2 GB of your disk.
set "ANSWER="
set /p "ANSWER=Go on? [Y/n] "
if /i "%ANSWER:~0,1%"=="n" exit /b 1
:go
%PY% -m pip install --user --quiet --disable-pip-version-check ncnn numpy pillow
if %errorlevel% neq 0 goto failed
%PY% -B tools\textures.py export
if %errorlevel% neq 0 goto failed
%PY% -B tools\upscale.py textures\original textures\hd
if %errorlevel% neq 0 goto failed
echo.
echo Done. The game shows them from its next start on, unless you have chosen others
echo in Settings, Picture, Textures. Its original view, in software, has no use for them.
if /i not "%~1"=="-Yes" pause
exit /b 0
:failed
echo.
echo That did not work: the lines above say why.
if /i not "%~1"=="-Yes" pause
exit /b 1
