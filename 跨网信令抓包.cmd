@echo off
setlocal
cd /d "%~dp0"
set "BIN=dist"
if not exist "dist\CampusCallStudy.exe" set "BIN=windows-x64"
if not exist "%BIN%\CampusCallStudy.exe" (echo Study client missing. & pause & exit /b 1)
if not exist "%BIN%\openh264.dll" (
  echo OpenH264 Video Codec provided by Cisco Systems, Inc.
  echo License: licenses\OpenH264-binary.txt
  choice /C YN /M "Download OpenH264 from Cisco"
  if errorlevel 2 exit /b 1
  "%BIN%\GetCodec.exe" --download || (pause & exit /b 1)
)
start "" "%BIN%\CampusCallStudy.exe"
