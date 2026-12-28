@echo off
setlocal
cd /d "%~dp0"
if exist "dist\data\host.bin" goto local
if not exist "windows-x64\Start.cmd" goto local
call "windows-x64\Start.cmd"
exit /b %errorlevel%
:local
call "dist\Start.cmd"
exit /b %errorlevel%
