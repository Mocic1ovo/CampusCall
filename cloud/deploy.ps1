param([Parameter(Mandatory)][string]$WorkerHost, [string]$WranglerJs)
$ErrorActionPreference='Stop'
Set-Location (Split-Path $PSScriptRoot)
if($WorkerHost -notmatch '^campuscall-signal\.[a-zA-Z0-9-]+\.workers\.dev$'){throw 'Invalid workers.dev hostname'}
Add-Type -AssemblyName System.Security
New-Item -Force -ItemType Directory dist/data | Out-Null
$path=Join-Path $PWD 'dist/data/host.bin'
$scope=[Security.Cryptography.DataProtectionScope]::CurrentUser
if(!(Test-Path -LiteralPath $path)){
  $bytes=New-Object byte[] 32
  [Security.Cryptography.RandomNumberGenerator]::Create().GetBytes($bytes)
  $payload=[Text.Encoding]::ASCII.GetBytes($WorkerHost+' '+[Convert]::ToBase64String($bytes))
  [IO.File]::WriteAllBytes($path,[Security.Cryptography.ProtectedData]::Protect($payload,$null,$scope))
}
$hostpair=[Text.Encoding]::ASCII.GetString([Security.Cryptography.ProtectedData]::Unprotect([IO.File]::ReadAllBytes($path),$null,$scope)).Split(' ')
if($hostpair[0] -ne $WorkerHost){throw 'Owner file belongs to another domain'}
$hash=[Security.Cryptography.SHA256]::Create().ComputeHash([Text.Encoding]::ASCII.GetBytes($hostpair[1]))
$owner=[BitConverter]::ToString($hash).Replace('-','').ToLowerInvariant()
$opts=@('deploy','-c','cloud/wrangler.jsonc','--var',"OWNER_HASH:$owner",'--keep-vars')
if($WranglerJs){node $WranglerJs @opts}else{wrangler @opts}
if($LASTEXITCODE){throw 'Cloudflare deployment failed'}
Set-Content -LiteralPath dist/signal.txt -Encoding ascii -Value $WorkerHost
