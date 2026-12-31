@echo off
setlocal
chcp 65001 >nul
cd /d "%~dp0"
if not defined MSYS2_ROOT set "MSYS2_ROOT=C:\msys64"
if not exist "%MSYS2_ROOT%\usr\bin\bash.exe" (
  echo Cannot find MSYS2 at %MSYS2_ROOT%.
  echo Edit MSYS2_ROOT in this file if installed elsewhere.
  pause
  exit /b 1
)
set "MSYSTEM=UCRT64"
set "CHERE_INVOKING=1"
set "PATH=%MSYS2_ROOT%\ucrt64\bin;%MSYS2_ROOT%\usr\bin;%PATH%"
"%MSYS2_ROOT%\usr\bin\bash.exe" ./build.sh --run
if errorlevel 1 (
  echo Build or launch failed. Copy the error above for troubleshooting.
)
pause
