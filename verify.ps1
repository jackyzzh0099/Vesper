$ErrorActionPreference='Stop'
Set-Location -LiteralPath $PSScriptRoot
Add-Type -AssemblyName System.Drawing
Add-Type -ReferencedAssemblies System.Drawing.Primitives -TypeDefinition @"
using System;
using System.Runtime.InteropServices;
public static class LightTest {
 [DllImport("user32.dll")] public static extern IntPtr SetThreadDpiAwarenessContext(IntPtr c);
 [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h,IntPtr dc,int flags);
 [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h,out System.Drawing.Rectangle r);
 [DllImport("user32.dll")] public static extern IntPtr SendMessage(IntPtr h,int msg,int w,int l);
 [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
}
"@
if(Get-Process Vesper -ErrorAction SilentlyContinue){throw 'Already running'}
$p=Start-Process -FilePath .\Vesper.exe -ArgumentList '--preview' -PassThru
Start-Sleep -Milliseconds 1100
$p.Refresh()
$h=$p.MainWindowHandle
if(!$h){throw 'No window'}
try{
$prevCtx=[LightTest]::SetThreadDpiAwarenessContext(-4)
$r=[Drawing.Rectangle]::Empty
[void][LightTest]::GetWindowRect($h,[ref]$r)
$b=[Drawing.Bitmap]::new(($r.Width-$r.X),($r.Height-$r.Y))
$g=[Drawing.Graphics]::FromImage($b)
$d=$g.GetHdc()
[void][LightTest]::PrintWindow($h,$d,2)
$g.ReleaseHdc($d)
$b.Save((Join-Path $PSScriptRoot 'preview.png'))
$g.Dispose();$b.Dispose()
[void][LightTest]::SetThreadDpiAwarenessContext($prevCtx)
[void][LightTest]::SendMessage($h,16,0,0)
if([LightTest]::IsWindowVisible($h)){throw 'Close failed'}
[void][LightTest]::SendMessage($h,32769,1,514)
if(![LightTest]::IsWindowVisible($h)){throw 'Tray callback failed'}
'PASS hide, tray callback'
}finally{
[void][LightTest]::SendMessage($h,273,401,0)
if(!$p.WaitForExit(5000)){throw 'Exit failed'}
"Exit code $($p.ExitCode)"
}
