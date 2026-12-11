@echo off
"%~dp0build\VietKeyboard.exe" --install
if errorlevel 1 pause
