$ErrorActionPreference='Stop'
Set-Location -LiteralPath $PSScriptRoot
$k='HKCU:\Software\Vesper'
if((Test-Path $k) -or (Get-Process lumos,Vesper -ErrorAction SilentlyContinue)){throw 'Clean first launch required'}
function Get-InternalLevel { [int](Get-CimInstance -Namespace root/wmi WmiMonitorBrightness -Filter 'Active=TRUE').CurrentBrightness }
Add-Type -TypeDefinition @"
using System;
using System.Runtime.InteropServices;
public class TestExit {
 [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h,int m,int w,int l);
}
"@
$base=Get-InternalLevel
if($base -lt 30 -or $base -gt 90){throw 'Outside test range'}
[byte[]]$data=foreach($i in 1,2,($base-4),20,200,0,-2){[BitConverter]::GetBytes([int]$i)}
$p=$null
try{
New-Item $k | Out-Null
New-ItemProperty $k -Name Options -PropertyType Binary -Value $data | Out-Null
$p=Start-Process -FilePath .\Vesper.exe -PassThru
"Before $base"
foreach($i in 1..26){
Start-Sleep -Milliseconds 450
$cur=Get-InternalLevel
"Sample $i = $cur"; if($i%4 -eq 0){.\diagnose.exe}
if($cur -ne $base){Start-Sleep -Milliseconds 600; "Settled $(Get-InternalLevel)";break}
}
}finally{
if($p -and !$p.HasExited){
$p.Refresh()
if(!$p.MainWindowHandle){throw 'No window'}
[void][TestExit]::PostMessage($p.MainWindowHandle,273,401,0)
if(!$p.WaitForExit(5500)){throw 'Exit failed'}
}
Start-Sleep -Milliseconds 500
"After $(Get-InternalLevel)"
if((Get-Item $k).GetValue('Options') -and [Convert]::ToBase64String((Get-Item $k).GetValue('Options')) -eq [Convert]::ToBase64String($data)){Remove-ItemProperty $k -Name Options}
if(!(Get-Item $k).ValueCount){Remove-Item -LiteralPath $k}else{'Check pending record'}
}
