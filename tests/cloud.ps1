# Opt-in only. Uses live Cloudflare signaling and STUN, never a real camera/mic.
$ErrorActionPreference='Stop'
Set-Location (Split-Path $PSScriptRoot)
$exe=(Resolve-Path dist/CampusCall.exe).Path
$env:CAMPUS_TEST_ROOM=[guid]::NewGuid().ToString('N')
$peers=@()
try {
    $peers+=Start-Process -FilePath $exe -ArgumentList '--lab','A','--mode','cloud' -WindowStyle Hidden -PassThru
    for($i=0;$i -lt 95;$i++){
        Start-Sleep -Milliseconds 300
        if($peers[0].HasExited){throw 'Owner exited'}
        if(Test-Path tests/results/cloud-A.log){
            $text=Get-Content -Raw tests/results/cloud-A.log -Encoding utf8
            if($text -match '等待对方加入'){break}
            if($text -match '失败|不可用|被占用|断开'){throw $text}
        }
    }
    if($i -eq 95){throw 'Worker not ready'}
    $peers+=Start-Process -FilePath $exe -ArgumentList '--lab','B','--mode','cloud' -WindowStyle Hidden -PassThru
    foreach($p in $peers){if(!$p.WaitForExit(42000) -or $p.ExitCode -ne 0){throw 'Cloud test timeout or abnormal exit'}}
    python -X utf8 tests/verify.py cloud
    if($LASTEXITCODE){throw 'Media or SIP verification failed'}
}finally{
    foreach($p in $peers){if(!$p.HasExited){$p.Kill()}}
    Remove-Item Env:CAMPUS_TEST_ROOM -ErrorAction SilentlyContinue
}
