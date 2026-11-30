@echo off
setlocal
pushd "%~dp0"
call scripts\python.cmd -m vietgpt demo
if errorlevel 1 pause
popd
