param([ValidateSet('voice','video','ice','reject')][string]$Mode='video')
$ErrorActionPreference='Stop'
Set-Location (Split-Path $PSScriptRoot)
$env:TEMP=$env:TMP=(Resolve-Path .work/temp).Path
$exe=(Resolve-Path dist/CampusCall.exe).Path
$procs=@()
try {
    foreach($peer in 'B','A'){
        $procs+=Start-Process -FilePath $exe -ArgumentList '--lab',$peer,'--mode',$Mode -WindowStyle Hidden -PassThru
        Start-Sleep -Milliseconds 1250
    }
    foreach($p in $procs){if(!$p.WaitForExit(30000)){throw 'Test peer timeout'}; "Exit $($p.Id) = $($p.ExitCode)"}
    if($procs.Where({$_.ExitCode -ne 0}).Count){throw "A test peer exited abnormally."}
    python tests/verify.py $Mode
    if($LASTEXITCODE){throw "Test failed: $Mode"}
    python tests/packets.py $Mode
    if($LASTEXITCODE){throw "Trace creation failed: $Mode"}
}finally{
    foreach($p in $procs){if(!$p.HasExited){$p.Kill()}}
}
