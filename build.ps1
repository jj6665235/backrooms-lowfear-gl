# Build BackroomsGL with MinGW-w64 (g++), no CMake required.
#   .\build.ps1            -> build\BackroomsGL.exe
#   .\build.ps1 -Console   -> also keep a console window (debug output)
param([switch]$Console)
$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent $MyInvocation.MyCommand.Definition
$mingw = ''
$cmd = Get-Command g++ -ErrorAction SilentlyContinue
if ($cmd) {
    $mingw = Split-Path $cmd.Source
} else {
    # common MinGW-w64 install locations, used when PATH has not been updated yet
    $candidates = @(
        'C:\mingw64\bin',
        'C:\msys64\mingw64\bin',
        'C:\Program Files\mingw64\bin',
        'C:\TDM-GCC-64\bin',
        'D:\mingw64\bin',
        'E:\mingw64\bin',
        'F:\mingw64\bin'
    )
    foreach ($c in $candidates) {
        if (Test-Path (Join-Path $c 'g++.exe')) { $mingw = $c; break }
    }
}
if (-not $mingw) {
    throw 'MinGW-w64 g++ not found. Install MinGW-w64 and add its bin directory to PATH, then run again.'
}

$gxx = Join-Path $mingw 'g++.exe'
$gcc = Join-Path $mingw 'gcc.exe'
$ar = Join-Path $mingw 'ar.exe'

$glfwSrc = Join-Path $root 'third_party\glfw'
$gladInc = Join-Path $root 'third_party\glad\include'
$gladSrc = Join-Path $root 'third_party\glad\src\glad.c'
$glmInc = Join-Path $root 'third_party\glm'
$build = Join-Path $root 'build'
$objDir = Join-Path $build 'obj'
New-Item -ItemType Directory -Force -Path $objDir | Out-Null

$common = @('-O2', '-DNDEBUG', '-fexec-charset=UTF-8')

# ---------- 1) GLFW static library ----------
$glfwSources = @(
    'context.c', 'init.c', 'input.c', 'monitor.c', 'platform.c', 'vulkan.c', 'window.c',
    'egl_context.c', 'osmesa_context.c',
    'null_init.c', 'null_joystick.c', 'null_monitor.c', 'null_window.c',
    'win32_init.c', 'win32_joystick.c', 'win32_module.c', 'win32_monitor.c',
    'win32_thread.c', 'win32_time.c', 'win32_window.c', 'wgl_context.c'
) | ForEach-Object { Join-Path $glfwSrc "src\$_" }

$glfwLib = Join-Path $build 'libglfw3.a'
$needGlfw = -not (Test-Path $glfwLib)
if (-not $needGlfw) {
    $libTime = (Get-Item $glfwLib).LastWriteTime
    foreach ($s in $glfwSources) { if ((Get-Item $s).LastWriteTime -gt $libTime) { $needGlfw = $true; break } }
}
if ($needGlfw) {
    Write-Host '[1/2] building GLFW 3.4 ...'
    $objs = @()
    foreach ($s in $glfwSources) {
        $o = Join-Path $objDir ((Split-Path $s -Leaf) -replace '\.c$', '.o')
        & $gcc -c $s -o $o @common "-I$(Join-Path $glfwSrc 'include')" "-I$(Join-Path $glfwSrc 'src')" -D_GLFW_WIN32 -DUNICODE -D_UNICODE
        if ($LASTEXITCODE -ne 0) { throw "GLFW compile failed: $s" }
        $objs += $o
    }
    if (Test-Path $glfwLib) { Remove-Item $glfwLib -Force }
    & $ar rcs $glfwLib @objs
    if ($LASTEXITCODE -ne 0) { throw 'GLFW archive failed' }
} else {
    Write-Host '[1/2] GLFW up to date.'
}

# ---------- 2) glad + application ----------
Write-Host '[2/2] building BackroomsGL ...'
$gladObj = Join-Path $objDir 'glad.o'
& $gcc -c $gladSrc -o $gladObj @common "-I$gladInc"
if ($LASTEXITCODE -ne 0) { throw 'glad compile failed' }

$srcs = Get-ChildItem (Join-Path $root 'src') -Filter '*.cpp' | ForEach-Object { $_.FullName }
$exe = Join-Path $build 'BackroomsGL.exe'
$extra = @()
if (-not $Console) { $extra += '-mwindows' }
& $gxx @srcs $gladObj -o $exe @common -std=c++17 `
    "-I$(Join-Path $root 'src')" "-I$gladInc" "-I$glmInc" "-I$(Join-Path $glfwSrc 'include')" `
    "-L$build" -lglfw3 -lopengl32 -lgdi32 -luser32 -lshell32 `
    -static-libgcc -static-libstdc++ @extra
if ($LASTEXITCODE -ne 0) { throw 'link failed' }
Write-Host "BUILD OK -> $exe"
