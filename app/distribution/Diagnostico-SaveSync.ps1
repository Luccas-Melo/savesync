param([string]$OutputPath = (Join-Path ([Environment]::GetFolderPath('Desktop')) 'SaveSync-diagnostico.json'))
function Get-PackageHash([string]$LiteralPath,[string]$Algorithm='SHA256') {
    $stream=[IO.File]::OpenRead($LiteralPath)
    $sha=[Security.Cryptography.SHA256]::Create()
    try { return @{Hash=([BitConverter]::ToString($sha.ComputeHash($stream))).Replace('-','')} }
    finally { $sha.Dispose(); $stream.Dispose() }
}
$ErrorActionPreference='Stop'
try {
    $root=$PSScriptRoot
    $files=@('savesync.exe','savesync-cli.exe','WebView2Loader.dll','manifest.bin','webui\index.html','switch-catalog.tsv','switch-media.idx','switch-media.bin')
    $components=@($files | ForEach-Object { @{component=$_;present=(Test-Path -LiteralPath (Join-Path $root $_) -PathType Leaf)} })
    $signature='Absent'
    if (Test-Path -LiteralPath (Join-Path $root 'savesync.exe')) { try { $signature=[string](Get-AuthenticodeSignature -LiteralPath (Join-Path $root 'savesync.exe')).Status } catch { $signature='Unavailable' } }
    $runtime=@('HKCU:\Software\Microsoft\EdgeUpdate\Clients','HKLM:\Software\Microsoft\EdgeUpdate\Clients','HKLM:\Software\WOW6432Node\Microsoft\EdgeUpdate\Clients')
    $runtimeCheck='checked'
    $webview=@(foreach($key in $runtime){try { if(Test-Path $key){Get-ChildItem $key | ForEach-Object { $p=Get-ItemProperty $_.PSPath; if ($p.PSObject.Properties['name'] -and $p.name -like '*WebView2*' -and $p.PSObject.Properties['pv']) { $p.pv } }}}catch{$runtimeCheck='unavailable'}})
    $mismatches=@()
    $manifest=Join-Path $root 'SHA256SUMS.txt'
    if(Test-Path -LiteralPath $manifest){foreach($line in Get-Content -LiteralPath $manifest){
        if($line -notmatch '^([a-fA-F0-9]{64})  (.+)$'){ $mismatches+='invalid-manifest';continue }
        $hash=$Matches[1];$name=$Matches[2]
        if($name -match '[:\\]' -or $name.StartsWith('/') -or $name -match '(^|/)\.{1,2}(/|$)'){ $mismatches+='invalid-path';continue }
        $file=Join-Path $root $name
        if(!(Test-Path -LiteralPath $file -PathType Leaf) -or (Get-PackageHash -LiteralPath $file -Algorithm SHA256).Hash -ne $hash){$mismatches+=$name}
    }}else{$mismatches+='missing-manifest'}
    $report=@{product='SaveSync';generated=[DateTime]::UtcNow.ToString('o');windows=[Environment]::OSVersion.Version.ToString();is64Bit=[Environment]::Is64BitOperatingSystem;webView2Check=$runtimeCheck;webView2Versions=$webview;signature=$signature;components=$components;integrityFailures=$mismatches;running=@(Get-Process savesync -ErrorAction SilentlyContinue).Count -gt 0;privacy='Não inclui nomes de jogos, caminhos de saves, logs, configurações ou credenciais.'}
    $report | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath $OutputPath -Encoding UTF8
    Write-Output "Diagnóstico salvo em: $OutputPath"
    exit 0
}catch{Write-Error -ErrorAction Continue $_.Exception.Message;exit 1}
