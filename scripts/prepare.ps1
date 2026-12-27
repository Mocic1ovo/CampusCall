$ErrorActionPreference='Stop'
Set-Location (Split-Path $PSScriptRoot)
foreach ($f in '.work/temp','.work/tools','.work/deps'){New-Item -Force -ItemType Directory $f|Out-Null}
$env:TEMP=$env:TMP=(Resolve-Path .work/temp).Path
if(!(Test-Path .work/tools/cmake/data/bin/cmake.exe) -or !(Test-Path .work/tools/bin/ninja.exe)){
  python -m pip install --no-cache-dir --disable-pip-version-check --target .work/tools cmake==3.31.6 ninja==1.11.1.4 --index-url https://pypi.org/simple
  if($LASTEXITCODE){throw 'CMake/Ninja setup failed'}
}
Set-Location .work/deps
function Get-CampusDependency($url,$file,$hash,$expected){
  if(!(Test-Path $file)){curl.exe -fsSL --retry 2 -o $file $url; if($LASTEXITCODE){throw "Download failed: $file"}}
  if((Get-FileHash -LiteralPath $file).Hash -ne $hash){throw "File differs from tested build: $file"}
  if(!(Test-Path $expected)){
    if($file.EndsWith('.zip') -or $file.EndsWith('.gz')){tar.exe -xf $file}
    else{python -c "import bz2,pathlib as p;p.Path('openh264.dll').write_bytes(bz2.decompress(p.Path('h264.bz2').read_bytes()))"}
    if($LASTEXITCODE -or !(Test-Path $expected)){throw "Extraction failed: $file"}
  }
}
Get-CampusDependency 'https://codeload.github.com/pjsip/pjproject/zip/refs/tags/2.18' 'pj.zip' '6767DF1355CFD9EAC80E50BA1187C2F27FCD30DD61D0E76098A219576B3FC8C5' 'pjproject-2.18/CMakeLists.txt'
Get-CampusDependency 'https://github.com/libsdl-org/SDL/releases/download/release-2.32.10/SDL2-devel-2.32.10-VC.zip' 'sdl.zip' 'AF347939395A58B365846AAEA27391E69F9EC9D4DD650D6AC40802159B418A6E' 'SDL2-2.32.10/lib/x64/SDL2.dll'
Get-CampusDependency 'https://codeload.github.com/cisco/openh264/zip/refs/tags/v2.6.0' 'h264.zip' 'B1CA643EADBBF16F74C86A66AB487F38691D8DBDDA435683B149B2CE2C8077EC' 'openh264-2.6.0/codec/api/wels/codec_api.h'
Get-CampusDependency 'https://ciscobinary.openh264.org/openh264-2.6.0-win64.dll.bz2' 'h264.bz2' 'DAB5F2A872777F9A58B69BFA9FBCF20D9F82F2D6EC91383FD70BFF49BD34AC9F' 'openh264.dll'
Get-CampusDependency 'https://sourceware.org/pub/bzip2/bzip2-1.0.8.tar.gz' 'bz.tar.gz' 'AB5A03176EE106D3F0FA90E381DA478DDAE405918153CCA248E682CD0C4A2269' 'bzip2-1.0.8/bzlib.c'
if((Get-AuthenticodeSignature openh264.dll).Status -ne 'Valid'){throw 'Cisco signature validation failed'}
Set-Location ../..
