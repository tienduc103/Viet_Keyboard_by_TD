@echo off
setlocal
pushd "%~dp0"
call scripts\python.cmd scripts\verify_vendor.py
if errorlevel 1 goto failed
call scripts\python.cmd -m unittest discover -s tests -v
if errorlevel 1 goto failed
build\VietKeyboard.exe --self-test
if errorlevel 1 goto failed
call scripts\python.cmd scripts\test_tsf.py
if errorlevel 1 goto failed
call scripts\python.cmd scripts\test_personal_native.py
if errorlevel 1 goto failed
call scripts\python.cmd scripts\test_personal_focus.py
if errorlevel 1 goto failed
call scripts\python.cmd scripts\test_activity_log.py
if errorlevel 1 goto failed
call scripts\python.cmd scripts\test_candidates.py
if errorlevel 1 goto failed
popd
exit /b 0
:failed
popd
exit /b 1
