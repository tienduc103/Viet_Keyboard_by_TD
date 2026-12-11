@echo off
setlocal EnableExtensions EnableDelayedExpansion
pushd "%~dp0"

if not exist "build\VietKeyboard.exe" (
  echo Khong tim thay build\VietKeyboard.exe.
  popd
  exit /b 1
)

set "ARENA_EXE=%ProgramFiles%\XArena\Arena.exe"
if not exist "!ARENA_EXE!" set "ARENA_EXE=%ProgramFiles(x86)%\XArena\Arena.exe"
if not exist "!ARENA_EXE!" (
  echo Khong tim thay XArena trong Program Files hoac Program Files ^(x86^).
  popd
  exit /b 1
)

powershell.exe -NoProfile -Command "$admin = ([Security.Principal.WindowsPrincipal] [Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator); if ($admin) { exit 0 } else { exit 1 }"
if errorlevel 1 (
  powershell.exe -NoProfile -Command "try { Start-Process -FilePath ([IO.Path]::GetFullPath('%~f0')) -Verb RunAs; exit 0 } catch { Write-Error $_; exit 1 }"
  set "VG_RESULT=!ERRORLEVEL!"
  popd
  exit /b !VG_RESULT!
)

"build\VietKeyboard.exe" --quit >nul 2>&1
powershell.exe -NoProfile -Command "$deadline = (Get-Date).AddSeconds(10); while ((Get-Process VietKeyboard -ErrorAction SilentlyContinue) -and (Get-Date) -lt $deadline) { Start-Sleep -Milliseconds 200 }; if (Get-Process VietKeyboard -ErrorAction SilentlyContinue) { exit 1 }"
if errorlevel 1 (
  echo Khong the dung phien Viet Keyboard by TD dang chay. Hay thoat Viet Keyboard by TD tu khay he thong roi thu lai.
  popd
  exit /b 2
)

start "" "%~dp0build\VietKeyboard.exe"
powershell.exe -NoProfile -Command "$deadline = (Get-Date).AddSeconds(10); while (-not (Get-Process VietKeyboard -ErrorAction SilentlyContinue) -and (Get-Date) -lt $deadline) { Start-Sleep -Milliseconds 200 }; if (-not (Get-Process VietKeyboard -ErrorAction SilentlyContinue)) { exit 1 }"
if errorlevel 1 (
  echo Viet Keyboard by TD khong khoi dong duoc. XArena chua duoc mo.
  popd
  exit /b 3
)

rem XArena writes its crash database to the current directory, so run it from its own folder.
for %%I in ("!ARENA_EXE!") do set "ARENA_DIR=%%~dpI"
set "ARENA_DIR=!ARENA_DIR:~0,-1!"
start "" /D "!ARENA_DIR!" "!ARENA_EXE!"
popd
