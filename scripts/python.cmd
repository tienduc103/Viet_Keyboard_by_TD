@echo off
setlocal
set "VG_PYTHON=%USERPROFILE%\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe"
if exist "%VG_PYTHON%" (
    "%VG_PYTHON%" %*
    exit /b
)
where py >nul 2>nul
if not errorlevel 1 (
    py -3 %*
    exit /b
)
echo Python 3.10+ is required. Install Python with Tk, then reopen this launcher.
exit /b 1
