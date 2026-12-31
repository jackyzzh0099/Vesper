# Offline end-to-end test. Only the helper resource in the test directory
# receives a fixture instead of GitHub data. Never touch the installed app.
$ErrorActionPreference='Stop'
Set-Location -LiteralPath $PSScriptRoot
$root=New-Item -ItemType Directory -Path ('build/update-test-'+[guid]::NewGuid().ToString('N'))
Copy-Item -Path light.rc,light.ico,light.manifest,version.h,update-tests.cpp,update-process.hpp,updater.ps1 -Destination $root
Set-Location $root
function Build-TestExe($file) {
    windres light.rc -O coff -o test.o
    if($LASTEXITCODE){throw 'resource'}
    g++ -std=c++20 -Os -static -s update-tests.cpp test.o -o $file
    if($LASTEXITCODE){throw 'compile'}
}
Build-TestExe Vesper.exe
.\Vesper.exe test
if($LASTEXITCODE){throw 'parser'}
$version=(Get-Item Vesper.exe).VersionInfo.FileVersion
$expectedHash=(Get-FileHash Vesper.exe).Hash
Compress-Archive -LiteralPath Vesper.exe -DestinationPath fixture.zip
$hash=(Get-FileHash fixture.zip).Hash
$size=(Get-Item fixture.zip).Length
$src=Get-Content -Raw updater.ps1
$src=$src.Replace("[Environment]::GetFolderPath('LocalApplicationData')",'[IO.Path]::GetDirectoryName($exe)')
$fixture=@{
    draft=$false;prerelease=$false;tag_name="v$version"
    assets=@(@{name='Vesper-Windows-x64.zip';state='uploaded';size=$size;digest="sha256:$hash"
      browser_download_url="https://github.com/jackyzzh0099/Vesper/releases/download/v$version/Vesper-Windows-x64.zip"})
}
. .\updater.ps1 -Library
if(Read-VesperRelease $fixture ([version]$version)){throw 'same version'}
if(Read-VesperRelease $fixture ([version]'99999.0.0')){throw 'downgrade'}
foreach($flag in 'draft','prerelease'){
    $fixture[$flag]=$true
    $rejected=$false
    try{Read-VesperRelease $fixture ([version]'0.0.1')}catch{$rejected=$true}
    if(!$rejected){throw $flag}
    $fixture[$flag]=$false
}
'PASS update version and release filters'
$json=ConvertTo-Json $fixture -Depth 4 -Compress
$json=[Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes($json))
$src=$src.Substring(0,$src.IndexOf('        Add-Type -AssemblyName System.Net.Http'))+
    '        $json=[Text.Encoding]::UTF8.GetString([Convert]::FromBase64String('''+$json+'''))'+
    [Environment]::NewLine+$src.Substring($src.IndexOf('        $asset = Read-VesperRelease'))
$src=$src.Replace('$http.GetByteArrayAsync($asset.Url).GetAwaiter().GetResult()',"[IO.File]::ReadAllBytes([IO.Path]::Combine([IO.Path]::GetDirectoryName(`$exe),'fixture.zip'))")
Set-Content updater.ps1 $src -Encoding ascii
Set-Content version.h @('#define VESPER_VERSION "0.0.1"','#define VESPER_NUMERIC_VERSION 0,0,1,0') -Encoding ascii
Build-TestExe old.exe
$old=(Get-FileHash old.exe).Hash
foreach($case in 'corrupt','exit','restart','rollback'){
    $dir=New-Item -ItemType Directory $case
    Copy-Item fixture.zip $dir
    Copy-Item old.exe "$dir\Vesper.exe"
    if($case -eq 'rollback'){New-Item "$dir\fail-start" -ItemType File | Out-Null}
    $mode=if($case -eq 'rollback'){'restart'}else{$case}
    & "$dir\Vesper.exe" $mode
    if($LASTEXITCODE){throw "$case exit $LASTEXITCODE"}
    for($i=0;$i -lt 100;$i++){
        Start-Sleep -Milliseconds 100
        $current=(Get-FileHash "$dir\Vesper.exe").Hash
        $started=Test-Path "$dir\started"
        if($case -eq 'corrupt' -and $current -eq $old){break}
        if($case -eq 'rollback' -and (Test-Path "$dir\attempted") -and $current -eq $old){break}
        if($case -in 'exit','restart' -and $current -eq $expectedHash -and $started -eq ($case -eq 'restart') -and (Get-ChildItem "$dir\*.bak").Count -eq 1){break}
    }
    if($i -ge 100){throw "$case failed"}
    "PASS update $case"
}
