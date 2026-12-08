@echo off
rem Build BackroomsGL with MinGW-w64 (no CMake needed).
rem Requires g++ in PATH. Example: set PATH=C:\mingw64\bin;%PATH%
setlocal
cd /d "%~dp0"

where g++ >nul 2>nul
if errorlevel 1 (
  echo MinGW-w64 g++ was not found in PATH.
  echo Please install MinGW-w64 and add its bin directory to PATH, then run this file again.
  pause
  exit /b 1
)

powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0build.ps1" -Console %*
if errorlevel 1 (
  echo.
  echo Build failed.
  pause
  exit /b 1
)

echo.
echo Build finished: build\BackroomsGL.exe
pause
