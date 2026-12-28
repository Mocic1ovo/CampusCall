@echo off
setlocal
cd /d "%~dp0.."
if exist V:\ (echo Drive V: in use. & exit /b 1)
subst V: "%CD%" || exit /b 1
pushd V:\
call :build > .work\build.log 2>&1
set result=%errorlevel%
popd
subst V: /d
if not "%result%"=="0" echo Build failed. See .work\build.log
exit /b %result%
:build
set TEMP=V:\.work\temp
set TMP=%TEMP%
python scripts\loopback.py || exit /b 1
if not defined QT_ROOT set QT_ROOT=D:\Tools\Qt\5.12.12\msvc2017_64
if not defined VCVARS set VCVARS=D:\Tools\VS2017BuildTools\VC\Auxiliary\Build\vcvars64.bat
call "%VCVARS%" 10.0.19041.0 || exit /b 1
set PATH=V:\.work\tools\cmake\data\bin;V:\.work\tools\bin;%QT_ROOT%\bin;%PATH%
if not exist .work\deps\openh264.lib lib.exe /NOLOGO /def:scripts\codec.def /machine:X64 /out:.work\deps\openh264.lib || exit /b 1
cmake -S . -B .work/build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="%QT_ROOT%" || exit /b 1
if /i "%CAMPUS_STUDY_BUILD%"=="1" (
  cmake --build .work/build --target CampusCallStudy --parallel 6 || exit /b 1
) else (
  cmake --build .work/build --target CampusCall GetCodec --parallel 6 || exit /b 1
)
exit /b 0
