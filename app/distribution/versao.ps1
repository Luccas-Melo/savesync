$src = Join-Path $PSScriptRoot '..\src\api.c'
$t = Get-Content -LiteralPath $src -Raw
if ($t -match 'SS_VERSION_CURRENT\s+L"([0-9.]+)"') { $Matches[1] } else { '0.1.1' }