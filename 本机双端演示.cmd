@echo off
cd /d "%~dp0dist"
start "CampusCall B" "CampusCall.exe" --lab B --mode demo
start "CampusCall A" "CampusCall.exe" --lab A --mode demo
