# Atualização automática e instalação direta (18/12/2026)

## O que foi implementado

- **Verificação de atualização** em cada início e a cada 6h, consultando a última release no GitHub (`Luccas-Melo/savesync/releases/latest`).
- **Banner na biblioteca**: "Nova versão X disponível" com *Atualizar agora* / *Depois*.
- **Download em segundo plano** com barra de progresso (não congela a interface).
- **Instalação direta no app**: extrai o pacote, verifica `SHA256SUMS.txt` (ou gera e confere), faz backup da versão atual (`previous-<data>`), substitui os arquivos e reinicia o SaveSync automaticamente.
- **Comandos novos no agente** (`api.c`): `update-check`, `update-start`, `update-status`, `update-install`.
- **Arquivo**: `app/src/update.c` / `update.h` (WinHTTP + jsmn). Build incluído em `app/build.bat`.

## Requisito para receber atualizações

O app só enxerga atualizações se existir uma **release no GitHub** `dionesdf/savesync` com um ativo `.zip` (o pacote `SaveSync-release.zip`). Hoje o repositório ainda não tem releases, então o app informa "sem atualização" (resposta 404 do GitHub) — é o esperado.

Para publicar:
1. Gere o pacote com `SHA256SUMS.txt` (já incluso em `SaveSync-release.zip`).
2. Crie uma release no GitHub com tag semântica (`v0.1.1`, `v0.2.0`…) e anexe o `.zip`.
3. O app compara a tag com a versão atual (`SS_VERSION_CURRENT` em `api.c` / `SS_VERSION` em `main.c`) e baixa o ativo `.zip`.

## Teste

- `app/src/update_test.c` (não entra no build normal): valida parsing da release, escolha do ativo `.zip`, formato de data e comparação de versão. Compilar/rodar em ambiente MSVC.
- Caminho de instalação: extração + `SHA256SUMS.txt` verificado (testado), troca de arquivos com backup (testado em diretório de teste) e reinício por helper `update-helper.ps1`.

## Observações

- A atualização substitui a pasta onde está o `savesync.exe` em execução (ex.: `release\` ou `...\Programs\SaveSync\app`). A versão anterior fica em `previous-<data>`.
- Se o app estiver aberto, o helper aguarda ~6s, encerra o processo, troca os arquivos e reabre a nova versão.
- Dados (config, saves, tokens do Google) ficam fora da pasta do app e são preservados.