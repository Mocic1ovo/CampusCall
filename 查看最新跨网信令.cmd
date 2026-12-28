@echo off
setlocal
cd /d "%~dp0"
set "WS=.work\tools\WiresharkPortable\App\Wireshark\Wireshark.exe"
if not exist "%WS%" set "WS=%ProgramFiles%\Wireshark\Wireshark.exe"
if not exist "%WS%" goto browse
for /f "delims=" %%F in ('dir /b /o-d /a-d "captures\room-sip-*.pcap" 2^>nul') do for %%P in ("captures\%%F") do if %%~zP gtr 24 (
  start "" "%WS%" -r "captures\%%F" -Y sip
  exit /b
)
:browse
if exist "captures" (start "" "captures") else (echo No room capture yet. & pause)
