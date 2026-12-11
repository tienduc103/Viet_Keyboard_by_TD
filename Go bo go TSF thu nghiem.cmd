@echo off
setlocal
pushd "%~dp0"
rem Go dang ky ban trong %ProgramFiles%\VietKeyboard va ban cu dang ky tu build\ (neu co).
powershell.exe -NoProfile -Command "$script = [char]34 + (Resolve-Path 'scripts\tsf_register.ps1').Path + [char]34; $p = Start-Process -FilePath powershell.exe -ArgumentList @('-NoProfile','-ExecutionPolicy','Bypass','-File',$script,'-Action','uninstall') -Verb RunAs -Wait -PassThru; exit $p.ExitCode"
set "VG_RESULT=%ERRORLEVEL%"
popd
exit /b %VG_RESULT%
