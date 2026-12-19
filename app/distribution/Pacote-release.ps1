param(
  [string]$Build = (Join-Path $PSScriptRoot '..\build'),
  [string]$Dist  = $PSScriptRoot,
  [string]$Version = '0.1.0',
  [string]$Out
)
if (-not $Out) { $Out = Join-Path (Split-Path $Dist -Parent) "SaveSync-release-$Version.zip" }
$ErrorActionPreference = 'Stop'

$stage = Join-Path $env:TEMP ("savesync-pkg-" + [Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $stage -Force | Out-Null
try {
  $appFiles = @(
    'savesync.exe','savesync-cli.exe','WebView2Loader.dll',
    'manifest.bin','switch-catalog.tsv','switch-media.idx','switch-media.bin',
    'portable-games.json','TITLEDB-LICENSE.txt'
  )
  foreach ($f in $appFiles) {
    $src = Join-Path $Build $f
    if (!(Test-Path -LiteralPath $src)) { throw "Falta no build: $f" }
    Copy-Item -LiteralPath $src -Destination $stage
  }
  if (Test-Path -LiteralPath (Join-Path $Build 'webui')) {
    Copy-Item -LiteralPath (Join-Path $Build 'webui') -Destination (Join-Path $stage 'webui') -Recurse
  } else { throw "Falta build\webui" }

  # Ferramentas de instalação (entram no pacote, mas NÃO no SHA256SUMS nem no app instalado).
  Copy-Item -LiteralPath (Join-Path $Dist 'Install-SaveSync.ps1') $stage
  Copy-Item -LiteralPath (Join-Path $Dist 'Instalar ou atualizar.bat') $stage

  $exclude = @('SHA256SUMS.txt','Install-SaveSync.ps1','Instalar ou atualizar.bat')
  $sums = Join-Path $stage 'SHA256SUMS.txt'
  $lines = Get-ChildItem -Path $stage -Recurse -File |
    Where-Object { $exclude -notcontains $_.Name } |
    ForEach-Object {
      $rel = $_.FullName.Substring($stage.Length + 1).Replace('\','/')
      (Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash + '  ' + $rel
    }
  [IO.File]::WriteAllText($sums, ($lines -join "`n") + "`n", (New-Object System.Text.UTF8Encoding($false)))

  if (Test-Path -LiteralPath $Out) { Remove-Item -LiteralPath $Out -Force }
  Compress-Archive -Path (Join-Path $stage '*') -DestinationPath $Out -Force
  $entries = (Get-ChildItem -Path $stage -Recurse -File).Count
  Write-Output ("OK: " + $Out + " entries=" + $entries)
} finally {
  Remove-Item -LiteralPath $stage -Recurse -Force -ErrorAction SilentlyContinue
}