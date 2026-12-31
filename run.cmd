@echo off
setlocal
cd /d "%~dp0"
if not defined MSYS2_ROOT set "MSYS2_ROOT=C:\msys64"
set "PATH=%MSYS2_ROOT%\ucrt64\bin;%PATH%"
if not exist campus.exe (
  echo First run build_and_run.cmd to build the application.
  pause
  exit /b 1
)
start "" /wait "%~dp0campus.exe"
