@echo off
setlocal
pushd "%~dp0"
call scripts\python.cmd -m viet_keyboard demo
if errorlevel 1 pause
popd
