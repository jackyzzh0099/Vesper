# Embedded in Vesper.exe. Keep paths and network data out of command text.
param([int]$ParentId, [string]$Expected = '', [string]$Digest = '', [switch]$Restart, [switch]$Library)
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
$package = 'Vesper-Windows-x64.zip'
$repo = 'jackyzzh0099/Vesper'

function Read-VesperRelease($release, [version]$current) {
    $tag = [string]$release.tag_name
    if ($release.draft -ne $false -or $release.prerelease -ne $false -or
        $tag -cnotmatch '\Av(?:0|[1-9][0-9]{0,4})(?:\.(?:0|[1-9][0-9]{0,4})){2}\z') { throw 'tag' }
    if ([version]$tag.Substring(1) -le $current) { return }
    $assets = @($release.assets | Where-Object { $_.name -ceq $package })
    if ($assets.Count -ne 1) { throw 'asset' }
    $asset = $assets[0]
    $url = 'https://github.com/' + $repo + '/releases/download/' + $tag + '/' + $package
    if ($asset.browser_download_url -cne $url -or $asset.state -ne 'uploaded' -or
        $asset.digest -notmatch '\Asha256:[0-9a-f]{64}\z' -or
        [long]$asset.size -le 0 -or [long]$asset.size -gt 16777216) { throw 'metadata' }
    return [pscustomobject]@{Tag=$tag; Url=$url; Hash=$asset.digest.Substring(7); Length=[long]$asset.size}
}

function Get-VesperHash([byte[]]$bytes) {
    $sha = [Security.Cryptography.SHA256]::Create()
    try { $hash = [BitConverter]::ToString($sha.ComputeHash($bytes)).Replace('-','') }
    finally { $sha.Dispose() }
    return $hash
}
function Save-VesperStage($asset, [byte[]]$bytes, $target) {
    if ($bytes.Length -ne $asset.Length) { throw 'length' }
    if ((Get-VesperHash $bytes) -ne $asset.Hash) { throw 'checksum' }
    Add-Type -AssemblyName System.IO.Compression
    $data = [IO.MemoryStream]::new($bytes,$false)
    $zip = [IO.Compression.ZipArchive]::new($data,[IO.Compression.ZipArchiveMode]::Read)
    try {
        $entries = @($zip.Entries | Where-Object { $_.FullName -ceq 'Vesper.exe' })
        if ($entries.Count -ne 1 -or $entries[0].Length -gt 33554432) { throw 'exe' }
        $stream = $entries[0].Open()
        try {
            $out = [IO.File]::Open($target,'CreateNew','Write','None')
            try {
                $buffer = [byte[]]::new(65536)
                while (($n = $stream.Read($buffer,0,$buffer.Length)) -gt 0) {
                    if ($out.Length + $n -gt $entries[0].Length) { throw 'overflow' }
                    $out.Write($buffer,0,$n)
                }
                if ($out.Length -ne $entries[0].Length) { throw 'incomplete' }
            } finally { $out.Dispose() }
        } finally { $stream.Dispose() }
    } finally { $zip.Dispose(); $data.Dispose() }
    $info = [Diagnostics.FileVersionInfo]::GetVersionInfo($target)
    if ($info.ProductName -cne 'Vesper' -or ('v' + $info.FileVersion) -cne $asset.Tag) { throw 'version' }
}

function Start-VesperTray($exe) {
    $info = [Diagnostics.ProcessStartInfo]::new($exe,'--tray')
    $info.UseShellExecute = $false
    $info.WorkingDirectory = [IO.Path]::GetDirectoryName($exe)
    return [Diagnostics.Process]::Start($info)
}
function Install-VesperStage($stage,$exe,$backup) {
    $swapped = $false
    try {
        for ($i=0; $i -lt 20; $i++) {
            try { [IO.File]::Replace($stage,$exe,$backup); $swapped=$true; break }
            catch [IO.IOException] { Start-Sleep -Milliseconds 150 }
        }
        if (!$swapped) { throw 'replace' }
        if (!$Restart) { return }
        $child = Start-VesperTray $exe
        if ($child.WaitForExit(3500)) { throw 'startup' }
    } catch {
        if ($swapped) { [IO.File]::Replace($backup,$exe,[NullString]::Value) }
        if ($Restart) { [void](Start-VesperTray $exe) }
        throw
    }
}
if ($Library) { return }
$stage = $null
$committed = $false
try {
    $parent = [Diagnostics.Process]::GetProcessById($ParentId)
    [void]$parent.Handle # Retain the exit code even if the app exits before WaitForExit.
    $exe = $parent.MainModule.FileName
    $current = [version]$parent.MainModule.FileVersionInfo.FileVersion
    $cache = [IO.Path]::Combine([Environment]::GetFolderPath('LocalApplicationData'),'Vesper','Updates')
    if (!$Expected) {
        Add-Type -AssemblyName System.Net.Http
        [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
        $handler = [Net.Http.HttpClientHandler]::new()
        if ($env:HTTPS_PROXY -match '^https?://') { $handler.Proxy = [Net.WebProxy]::new($env:HTTPS_PROXY) }
        $http = [Net.Http.HttpClient]::new($handler)
        $http.Timeout = [TimeSpan]::FromSeconds(35)
        $http.MaxResponseContentBufferSize = 16777216
        $http.DefaultRequestHeaders.UserAgent.ParseAdd('Vesper/' + $current)
        $json = $http.GetStringAsync('https://api.github.com/repos/' + $repo + '/releases/latest').GetAwaiter().GetResult()
        $asset = Read-VesperRelease (ConvertFrom-Json -InputObject $json) $current
        if (!$asset) { [Console]::WriteLine('CURRENT'); return }
        [void][IO.Directory]::CreateDirectory($cache)
        $path = [IO.Path]::Combine($cache,$asset.Hash + '.zip')
        $stage = [IO.Path]::Combine($cache,[guid]::NewGuid().ToString('N') + '.tmp')
        if ([IO.File]::Exists($path) -and [IO.FileInfo]::new($path).Length -eq $asset.Length -and
            (Get-VesperHash ([IO.File]::ReadAllBytes($path))) -eq $asset.Hash) {
            $bytes = [IO.File]::ReadAllBytes($path)
        } else {
            $bytes = $http.GetByteArrayAsync($asset.Url).GetAwaiter().GetResult()
        }
        Save-VesperStage $asset $bytes $stage
        [IO.File]::WriteAllBytes($path,$bytes)
        [Console]::WriteLine('READY ' + $asset.Tag + ' ' + $asset.Hash)
        return
    }
    # The running app supplies the digest from this session, never from the cache.
    if ($Digest -notmatch '\A[0-9a-f]{64}\z' -or [version]$Expected.Substring(1) -le $current) { throw 'invalid' }
    $path = [IO.Path]::Combine($cache,$Digest + '.zip')
    $length = [IO.FileInfo]::new($path).Length
    if ($length -gt 16777216) { throw 'length' }
    $bytes = [IO.File]::ReadAllBytes($path)
    $asset = [pscustomobject]@{Tag=$Expected;Hash=$Digest;Length=$length}
    $stage = $exe + '.' + [guid]::NewGuid().ToString('N') + '.tmp'
    $backup = $exe + '.' + $current + '.' + [guid]::NewGuid().ToString('N').Substring(0,8) + '.bak'
    Save-VesperStage $asset $bytes $stage
    [Console]::WriteLine('STAGED')
    if ([Console]::ReadLine() -cne 'GO' -or !$parent.WaitForExit(15000) -or $parent.ExitCode -ne 0) { return }
    $committed = $true
    Install-VesperStage $stage $exe $backup
    try { [IO.File]::Delete($path) } catch {}
} catch {
    if (!$Expected -and $_.Exception.GetBaseException().Message -match '403|429') {
        [Console]::WriteLine('LIMIT')
    } elseif ($committed) {
        Add-Type -AssemblyName System.Windows.Forms
        [void][Windows.Forms.MessageBox]::Show('Update failed. Check Vesper and its backup in the installation folder.','Vesper')
    } else { [Console]::WriteLine('ERROR') }
} finally {
    if ($stage -and [IO.File]::Exists($stage)) { [IO.File]::Delete($stage) }
}
