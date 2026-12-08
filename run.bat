@echo off
rem Run the demo (optionally pass --seed N, --shot dir, --walktest ...)
setlocal
cd /d "%~dp0"
if not exist "build\BackroomsGL.exe" (
  echo build\BackroomsGL.exe not found - run build.bat first.
  pause
  exit /b 1
)
build\BackroomsGL.exe %*
