@echo off
setlocal
pushd "%~dp0"
if not exist "build\VietKeyboard.TSF.dll" (
  echo Chua co build\VietKeyboard.TSF.dll. Hay build TSF truoc.
  popd
  exit /b 1
)
rem Chep DLL vao %ProgramFiles%\VietKeyboard roi dang ky tu do (chi admin ghi duoc).
powershell.exe -NoProfile -Command "$script = [char]34 + (Resolve-Path 'scripts\tsf_register.ps1').Path + [char]34; $p = Start-Process -FilePath powershell.exe -ArgumentList @('-NoProfile','-ExecutionPolicy','Bypass','-File',$script,'-Action','install') -Verb RunAs -Wait -PassThru; exit $p.ExitCode"
set "VG_RESULT=%ERRORLEVEL%"
popd
exit /b %VG_RESULT%
