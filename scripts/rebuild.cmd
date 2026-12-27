@echo off
setlocal
cd /d "%~dp0.."
set PS=pwsh.exe -NoProfile
where pwsh.exe >nul 2>&1 || set PS=powershell.exe -NoProfile -ExecutionPolicy RemoteSigned
%PS% -File scripts\prepare.ps1 || exit /b 1
call scripts\build.cmd || exit /b 1
%PS% -File scripts\deploy.ps1 || exit /b 1
echo Ready: dist\CampusCall.exe
