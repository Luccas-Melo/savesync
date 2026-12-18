param(
    [string]$Destination = (Join-Path $env:LOCALAPPDATA 'Programs\SaveSync'),
    [switch]$NoShortcuts
)
function Get-PackageHash([string]$LiteralPath,[string]$Algorithm='SHA256') {
    $stream=[IO.File]::OpenRead($LiteralPath)
    $sha=[Security.Cryptography.SHA256]::Create()
    try { return @{Hash=([BitConverter]::ToString($sha.ComputeHash($stream))).Replace('-','')} }
    finally { $sha.Dispose(); $stream.Dispose() }
}
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
function Assert-NoLinks([string]$Path) {
    $cursor = [IO.Path]::GetFullPath($Path)
    while ($cursor) {
        if (Test-Path -LiteralPath $cursor) {
            if ((Get-Item -LiteralPath $cursor -Force).Attributes -band [IO.FileAttributes]::ReparsePoint) { throw 'A instalação não aceita pastas ou arquivos redirecionados por links.' }
        }
        $parent = [IO.Path]::GetDirectoryName($cursor)
        if ($parent -eq $cursor) { break }
        $cursor = $parent
    }
}
$stage = $null
$previous = $null
$moved = $false
try {
    if (Get-Process -Name savesync,savesync-cli -ErrorAction SilentlyContinue) { throw 'Encerre o SaveSync por Sair na bandeja antes de instalar ou atualizar.' }
    $source = [IO.Path]::GetFullPath($PSScriptRoot)
    $target = [IO.Path]::GetFullPath($Destination).TrimEnd('\')
    Assert-NoLinks $source
    Assert-NoLinks $target
    if ($target.StartsWith($source + '\', [StringComparison]::OrdinalIgnoreCase) -or $source.StartsWith($target + '\', [StringComparison]::OrdinalIgnoreCase) -or $source -eq $target) { throw 'Extraia o pacote em uma pasta diferente do destino da instalação.' }
    $marker = Join-Path $target 'SaveSync-install.json'
    if (Test-Path -LiteralPath $target) {
        if (@(Get-ChildItem -LiteralPath $target -Force).Count -and !(Test-Path -LiteralPath $marker)) { throw 'O destino contém arquivos de outra origem. Escolha uma pasta vazia.' }
        if (Test-Path -LiteralPath $marker) {
            Assert-NoLinks $marker
            $existing = Get-Content -LiteralPath $marker -Raw | ConvertFrom-Json
            if ($existing.product -ne 'SaveSync' -or $existing.format -ne 1) { throw 'A identificação da instalação é inválida.' }
        }
    }
    $manifest = Join-Path $source 'SHA256SUMS.txt'
    Assert-NoLinks $manifest
    $entries = @()
    $seen = @{}
    foreach ($line in Get-Content -LiteralPath $manifest) {
        if ($line -notmatch '^([a-fA-F0-9]{64})  (.+)$') { throw 'Lista de integridade inválida.' }
        $hash = $Matches[1]; $relative = $Matches[2]
        if ($relative -match '[:\\]' -or $relative.StartsWith('/') -or $relative -match '(^|/)\.{1,2}(/|$)' -or $relative -match '[. ](/|$)' -or $relative -match '(^|/)(CON|PRN|AUX|NUL|COM[0-9]|LPT[0-9])(\.|/|$)' -or $relative -match '[\x00-\x1f]') { throw 'A lista contém um caminho de arquivo inseguro.' }
        if ($seen.ContainsKey($relative)) { throw 'A lista contém arquivos duplicados.' }
        $seen[$relative] = $true
        if ($relative -match '(^|/)(config\.json|preferences\.json|api-token\.txt|google-tokens.*|google-oauth.*)$') { throw 'O pacote não deve conter dados pessoais.' }
        $file = [IO.Path]::GetFullPath((Join-Path $source $relative))
        if (!$file.StartsWith($source + '\', [StringComparison]::OrdinalIgnoreCase)) { throw 'Arquivo fora do pacote.' }
        Assert-NoLinks $file
        if (!(Test-Path -LiteralPath $file -PathType Leaf) -or (Get-PackageHash -LiteralPath $file -Algorithm SHA256).Hash -ne $hash) { throw "Pacote incompleto ou alterado: $relative. Extraia novamente a versão completa." }
        $entries += [pscustomobject]@{Relative=$relative;File=$file;Hash=$hash}
    }
    foreach ($required in @('savesync.exe','savesync-cli.exe','WebView2Loader.dll','webui/index.html','switch-media.idx','switch-media.bin','manifest.bin')) {
        if (!$seen.ContainsKey($required)) { throw "Falta um componente obrigatório: $required" }
    }
    New-Item -ItemType Directory -Path $target -Force | Out-Null
    $stage = Join-Path $target ('staging-' + [Guid]::NewGuid().ToString('N'))
    New-Item -ItemType Directory -Path $stage | Out-Null
    foreach ($entry in $entries) {
        $output = Join-Path $stage $entry.Relative
        New-Item -ItemType Directory -Path ([IO.Path]::GetDirectoryName($output)) -Force | Out-Null
        Copy-Item -LiteralPath $entry.File -Destination $output
        if ((Get-PackageHash -LiteralPath $output -Algorithm SHA256).Hash -ne $entry.Hash) { throw 'A verificação da cópia falhou. A versão anterior permanece preservada.' }
    }
    Copy-Item -LiteralPath $manifest -Destination (Join-Path $stage 'SHA256SUMS.txt')
    $current = Join-Path $target 'app'
    Assert-NoLinks $current
    if (Test-Path -LiteralPath $current) {
        $previous = Join-Path $target ('previous-' + [DateTime]::UtcNow.ToString('yyyyMMdd-HHmmss') + '-' + [Guid]::NewGuid().ToString('N').Substring(0,8))
        Move-Item -LiteralPath $current -Destination $previous
        $moved = $true
    }
    try { Move-Item -LiteralPath $stage -Destination $current; $stage=$null }
    catch { if ($moved -and !(Test-Path -LiteralPath $current)) { Move-Item -LiteralPath $previous -Destination $current; $moved=$false }; throw }
    @{product='SaveSync';format=1;installed=[DateTime]::UtcNow.ToString('o');previous=$previous} | ConvertTo-Json | Set-Content -LiteralPath $marker -Encoding UTF8
    if (!$NoShortcuts) {
        try {
            $shell = New-Object -ComObject WScript.Shell
            foreach ($folder in @([Environment]::GetFolderPath('Desktop'),[Environment]::GetFolderPath('Programs'))) {
                $shortcut=$shell.CreateShortcut((Join-Path $folder 'SaveSync.lnk'))
                $shortcut.TargetPath=Join-Path $current 'savesync.exe'; $shortcut.Arguments='--web'; $shortcut.WorkingDirectory=$current; $shortcut.IconLocation=$shortcut.TargetPath; $shortcut.Save()
            }
        } catch { Write-Warning 'Aplicativo instalado, mas não foi possível criar os atalhos. Abra savesync.exe na pasta app da instalação.' }
    }
    Write-Output 'SaveSync instalado/atualizado. Seus saves, configurações e autorização do Google Drive foram preservados.'
    Write-Output "Aplicativo: $current"
    if ($previous) { Write-Output 'A versão anterior foi preservada na pasta previous da instalação.' }
    exit 0
} catch {
    Write-Error -ErrorAction Continue $_.Exception.Message
    # Do not recursively delete a computed location after a failed update.
    if ($stage) { Write-Output 'Uma cópia incompleta pode ter sido preservada na pasta staging da instalação.' }
    exit 1
}
