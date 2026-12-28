@echo off
setlocal
cd /d "%~dp0"
if exist "dist\Start.cmd" (
    call "dist\Start.cmd" demo
) else (
    call "windows-x64\Start.cmd" demo
)
exit /b %errorlevel%
