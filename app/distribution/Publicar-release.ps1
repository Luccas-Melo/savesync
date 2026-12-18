param(
  [Parameter(Mandatory=$true)][string]$Version,
  [Parameter(Mandatory=$true)][string]$Zip,
  [string]$Repo = 'Luccas-Melo/savesync'
)
$ErrorActionPreference = 'Stop'
function Fail($msg) { Write-Error $msg; exit 1 }
if (!(Test-Path -LiteralPath $Zip)) { Fail "Zip nao encontrado: $Zip" }

# Token: GH_TOKEN/GITHUB_TOKEN, ou o salvo no git credential manager (Luccas-Melo).
$token = $env:GH_TOKEN
if (-not $token) { $token = $env:GITHUB_TOKEN }
if (-not $token) {
  try {
    $cred = ("protocol=https`nhost=github.com`n`n") | & git -c credential.helper=manager credential fill 2>$null
    $line = $cred | Where-Object { $_ -like 'password=*' } | Select-Object -First 1
    if ($line) { $token = $line -replace '^password=', '' }
  } catch { }
}
if (-not $token) { Fail 'Sem token GitHub. Defina GH_TOKEN (scope repo) ou configure o git credential para github.com.' }

$api = "https://api.github.com/repos/$Repo"
$leaf = Split-Path -Leaf $Zip
$tag = "v$Version"
$body = "SaveSync $Version. Pacote: $leaf (com SHA256SUMS.txt e scripts de instalacao). Repositorio publico: o app detecta esta e futuras releases com versao nova pelo menu Atualizar."
$auth = @('-H', "Authorization: Bearer $token", '-H', 'Accept: application/vnd.github+json')

function Api([string]$method, [string]$uri, $json) {
  $a = @('-s', '-X', $method) + $auth
  if ($null -ne $json) { $a += @('-H', 'Content-Type: application/json', '-d', $json) }
  $a += $uri
  return ((@(& curl.exe @a)) -join "`n")
}

$relId = $null
$list = (Api 'GET' "$api/releases?per_page=100") | ConvertFrom-Json
$rel = @($list) | Where-Object { $_.tag_name -eq $tag } | Select-Object -First 1

if ($rel) {
  Write-Output "Atualizando release $tag (id $($rel.id))..."
  $patchJson = @{ body = $body } | ConvertTo-Json -Depth 4 -Compress
  Api 'PATCH' "$api/releases/$($rel.id)" $patchJson | Out-Null
  foreach ($a in @($rel.assets)) {
    & curl.exe -s -o nul -X DELETE @auth "$api/releases/assets/$($a.id)"
  }
  $relId = $rel.id
} else {
  Write-Output "Criando release $tag..."
  $postJson = @{ tag_name = $tag; name = "SaveSync $Version"; body = $body; draft = $false; prerelease = $false } | ConvertTo-Json -Depth 4 -Compress
  $jsonFile = [IO.Path]::GetTempFileName()
  Set-Content -LiteralPath $jsonFile -Value $postJson -NoNewline -Encoding ASCII
  $raw = ((@(& curl.exe -s -X POST @auth -H 'Content-Type: application/json' --data-binary "@$jsonFile" "$api/releases")) -join "`n")
  Remove-Item -LiteralPath $jsonFile -Force -ErrorAction SilentlyContinue
  $created = $raw | ConvertFrom-Json
  if (-not $created -or -not $created.id) { Fail "Falha ao criar release: $raw" }
  $relId = $created.id
  Write-Output "release id=$relId"
}

$upload = "https://uploads.github.com/repos/$Repo/releases/$relId/assets"
$name = [Uri]::EscapeDataString($leaf)
& curl.exe -s -X POST -H "Authorization: Bearer $token" -H "Accept: application/vnd.github+json" -F "file=@$Zip" "$upload`?name=$name" | Out-Null
if ($LASTEXITCODE -ne 0) { Fail "Falha no upload do ativo (curl $LASTEXITCODE)." }

$final = (Api 'GET' "$api/releases/$relId") | ConvertFrom-Json
$asset = @($final.assets) | Where-Object { $_.name -eq $leaf } | Select-Object -First 1
if (-not $asset) { Fail "Ativo $leaf nao encontrado na release." }
Write-Output "OK: $tag -> $($asset.name) ($([math]::Round($asset.size/1MB,1)) MB)"
Write-Output "https://github.com/$Repo/releases/tag/$tag"
exit 0