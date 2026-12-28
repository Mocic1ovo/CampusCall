@echo off
cd /d "%~dp0"
if exist openh264.dll goto ready
echo OpenH264 Video Codec provided by Cisco Systems, Inc.
echo Download the signed Windows video component from ciscobinary.openh264.org?
echo License: licenses\OpenH264-binary.txt
choice /C YN /M "Download to this folder"
if errorlevel 2 exit /b 1
GetCodec.exe --download
if errorlevel 1 (echo Download or verification failed. & pause & exit /b 1)
:ready
if "%~1"=="demo" goto demo
start "" "CampusCall.exe"
exit /b 0
:demo
start "CampusCall B" "CampusCall.exe" --lab B --mode demo
start "CampusCall A" "CampusCall.exe" --lab A --mode demo
