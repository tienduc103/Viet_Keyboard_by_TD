@echo off
setlocal
pushd "%~dp0"
if not exist "build\VietGPT.TSF.dll" (
  echo Chua co build\VietGPT.TSF.dll. Hay build TSF truoc.
  popd
  exit /b 1
)
powershell.exe -NoProfile -Command "$dll = (Resolve-Path 'build\VietGPT.TSF.dll').Path; $quoted = [char]34 + $dll + [char]34; $p = Start-Process -FilePath $env:SystemRoot\System32\regsvr32.exe -ArgumentList @($quoted) -Verb RunAs -Wait -PassThru; exit $p.ExitCode"
set "VG_RESULT=%ERRORLEVEL%"
popd
exit /b %VG_RESULT%
