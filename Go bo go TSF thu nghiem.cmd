@echo off
setlocal
pushd "%~dp0"
if not exist "build\VietGPT.TSF.dll" (
  echo Khong tim thay build\VietGPT.TSF.dll de go dang ky.
  popd
  exit /b 1
)
powershell.exe -NoProfile -Command "$dll = (Resolve-Path 'build\VietGPT.TSF.dll').Path; $quoted = [char]34 + $dll + [char]34; $p = Start-Process -FilePath $env:SystemRoot\System32\regsvr32.exe -ArgumentList @('/u',$quoted) -Verb RunAs -Wait -PassThru; exit $p.ExitCode"
set "VG_RESULT=%ERRORLEVEL%"
popd
exit /b %VG_RESULT%
