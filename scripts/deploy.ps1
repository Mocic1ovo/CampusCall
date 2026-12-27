$ErrorActionPreference='Stop'
Set-Location (Split-Path $PSScriptRoot)
$env:TEMP=$env:TMP=(Resolve-Path .work/temp).Path
$QT=if($env:QT_ROOT){$env:QT_ROOT}else{'D:\Tools\Qt\5.12.12\msvc2017_64'}
$CRT=if($env:VC_REDIST_DIR){$env:VC_REDIST_DIR}else{'D:\Tools\VS2017BuildTools\VC\Redist\MSVC\14.16.27012\x64\Microsoft.VC141.CRT'}
foreach($sub in 'platforms','licenses'){New-Item -Force -ItemType Directory "dist/$sub" | Out-Null}
foreach($lib in 'Core','Gui','Widgets','Network'){Copy-Item "$QT/bin/Qt5$lib.dll" dist -Force}
Copy-Item "$QT/plugins/platforms/qwindows.dll" dist/platforms -Force
Copy-Item "$CRT/*.dll" dist -Force
Copy-Item '.work/deps/SDL2-2.32.10/lib/x64/SDL2.dll','.work/deps/openh264.dll' dist -Force
Copy-Item '.work/deps/pjproject-2.18/COPYING' dist/licenses/PJSIP-GPL.txt -Force
Copy-Item '.work/deps/openh264-2.6.0/LICENSE' dist/licenses/OpenH264.txt -Force
Copy-Item '.work/deps/SDL2-2.32.10/LICENSE.txt' dist/licenses/SDL2.txt -Force
Copy-Item '.work/deps/bzip2-1.0.8/LICENSE' dist/licenses/bzip2.txt -Force
Copy-Item 'scripts/runtime/*' dist -Recurse -Force
