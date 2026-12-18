# Refinamento visual e UX

Veja [alterações, componentes, testes e limitações de 30/10/2026](../docs/refinamento-visual-2026-10-30.md). A estrutura e as regras do sincronizador foram preservadas.

# Atualização de 30/10/2026

Veja [estado atual, correções, testes e limitações](../docs/continuacao-2026-10-30.md). O texto abaixo é o README anterior e contém números e descrições históricas que não foram todos revalidados.

# SaveSync

Agente de sincronização de saves de jogos/emuladores, escrito em **C11 + Win32**.
Compatível com o formato de dados do [EmuSync](https://github.com/emu-sync/EmuSync),
sem Electron, sem .NET, sem serviço e sem instalador.

- **1 arquivo .exe de 489 KB**, nenhuma DLL de runtime (só o loader do WebView2 ao lado)
- **~2 MB de memória privada** em idle; **0 extra** quando a janela está fechada
- Transporte **pasta** ou **rclone** (Drive, Dropbox, OneDrive, S3, ...)
- Detecção automática de saves pelo manifesto **Ludusavi** (13.905 jogos)
- **Ciclo de vida por processo**: puxa o save quando o jogo abre, envia quando fecha
- **UI em React** dentro do WebView2 + janela nativa de fallback
- **API local** por named pipe (com token), para CLI, plugins e automação

![Interface em React](../docs/screenshot-react.png)

## Build

Requisitos: **Visual Studio Build Tools** (MSVC + Windows SDK). Nada além disso.

```bat
cd app
build.bat            :: release  -> build\savesync.exe + build\savesync-cli.exe
build.bat debug      :: debug
```

O `manifest.bin` (índice Ludusavi, 1,76 MB) já está em `app\data\`. Para
regenerar quando o manifesto upstream mudar (precisa de Node):

```bat
cd _work\tools
npm install yaml
node make-manifest.mjs ..\manifest.yaml ..\..\app\data\manifest.bin
copy ..\..\app\data\manifest.bin ..\..\app\build\
```

## Uso

```bat
savesync.exe                      :: agente na bandeja (duplo clique abre a janela)
savesync.exe --window             :: ja abre a janela
savesync-cli.exe --init           :: cria %LOCALAPPDATA%\SaveSync\config.json
savesync-cli.exe --detect         :: lista jogos detectados e nao configurados
savesync-cli.exe --detect --add   :: adiciona todos eles ao config
savesync-cli.exe --status         :: estado de sincronizacao por jogo
savesync-cli.exe --sync           :: uma passada de sincronizacao
savesync-cli.exe --rclone "gdrive:EmuSync_Data"   :: troca para transporte rclone
savesync-cli.exe --rclone-test    :: testa a conexao com o remote
savesync-cli.exe --launch stardew "C:\Games\Stardew Valley.exe"  :: puxa o save e abre o jogo
savesync-cli.exe --history stardew        :: revisoes na nuvem
savesync-cli.exe --restore stardew 3      :: volta para a revisao 3
savesync-cli.exe --set-exe stardew "Stardew Valley.exe"          :: liga o save ao processo
savesync-cli.exe --add stardew "Stardew Valley" "D:\Saves\Stardew"
```

## Ciclo de vida (o "cycle hook")

Dois modos, os dois já funcionando:

**1. Vigia automático (bandeja).** A cada 2 s o agente tira um snapshot de
processos (`Toolhelp32`, ~1 ms) e compara com o campo `exe` de cada jogo:

```
processo apareceu  → se a nuvem for mais nova, baixa o save  (PRE-GAME PULL)
processo sumiu     → espera 5 s (handles fechando) e envia     (POST-GAME PUSH)
```

O nome do processo vem do próprio manifesto Ludusavi (seção `launch`), então
detectar o jogo já configura o vigia. Jogos sem `launch` no manifesto continuam
sincronizando pelo timer; use `--set-exe` para ligar o vigia na mão.

**2. Lançador (garantido).** `--launch <id> "<jogo.exe>" [args]` sincroniza
**antes** de criar o processo do jogo — é a única forma de garantir que o save
esteja atualizado antes do primeiro acesso:

```bat
savesync-cli.exe --launch stardew "C:\Games\Stardew Valley.exe"
```

No primeiro modo existe uma janela de ~2 s entre o jogo abrir e o pull ocorrer.
Na prática quase nenhum jogo lê o save no primeiro segundo, mas se você quer
garantia total, use o lançador (ou aponte o atalho da Steam para ele).

## Transporte (pasta ou rclone)

O agente fala com a "nuvem" através de uma camada fina de transporte
(`src/transport.c`), então o resto do código não sabe nem se importa onde os
arquivos moram:

| Transporte | Como funciona | Quando usar |
|---|---|---|
| `folder` | copia arquivos para uma pasta local/rede (`remote_path`) | pasta do Drive/Dropbox já sincronizada pelo cliente oficial, NAS, pen drive |
| `rclone` | chama `rclone copyto` para cada arquivo | Drive, Dropbox, OneDrive, S3 e +70 provedores com OAuth próprio |

```bat
:: o rclone precisa estar no PATH, ou passe o caminho completo
savesync-cli.exe --rclone "gdrive:EmuSync_Data"
savesync-cli.exe --rclone "onedrive:SaveSync" "C:\Tools\rclone.exe"
savesync-cli.exe --rclone-test
```

O `config.json` correspondente:

```json
{
  "transport": "rclone",
  "rclone_remote": "gdrive:EmuSync_Data",
  "rclone_path": ""
}
```

Detalhes de implementação:

- `rclone copyto` é executado **sem janela** (`CREATE_NO_WINDOW`), com
  stdout/stderr capturados em arquivo e resumidos no log.
- Exit code `3` do rclone = "arquivo não existe" → tratado como ausência normal,
  não como erro (é o caso de um jogo que só existe na nuvem).
- Falha de binário ausente/rede cai no log e a passada segue; nenhum transfer
  derruba o agente.
- Graças ao `copyto` por arquivo, o rclone já faz **delta**: só o ZIP do jogo
  alterado sobe.

## Interface

Duas janelas, mesma engine:

| Comando | O que abre | Custo |
|---|---|---|
| `savesync.exe` | só a bandeja | ~2 MB |
| `savesync.exe --web` | **UI em React** (WebView2) | +~177 MB com a janela aberta, **0 ao fechar** |
| `savesync.exe --window` | janela nativa Win32 (fallback) | +1 MB |

Fechar a janela **derruba os processos do WebView2** (medido: 6 processos → 0) e
o agente continua na bandeja em ~3,6 MB. O `--window` nativo existe para máquinas
sem o runtime do WebView2.

A UI em React vive em `app/ui/` (Vite) e conversa com o host C++ (`src/webui.cpp`)
via `chrome.webview.postMessage`. Build:

```bat
cd app\ui
npm install
npm run build      :: gera ui\dist, que o build.bat copia para build\webui
```

Pré-requisitos: **WebView2 Runtime** (já vem no Windows 10 21H2+/11) e a
`WebView2Loader.dll` que o `build.bat` copia ao lado do exe.

## API local

Pipe nomeado `\\.\pipe\savesync`, uma linha JSON por request, token exigido em
tudo menos `ping` (token em `%LOCALAPPDATA%\SaveSync\api-token.txt`).

```bat
savesync-cli.exe --api            :: sobe so a API (headless, sem bandeja)
savesync-cli.exe --api-call list
savesync-cli.exe --api-call sync:bomb-rush-cyberfunk
savesync-cli.exe --api-call history:stardew
savesync-cli.exe --api-call restore:stardew:3
```

Comandos: `ping`, `list`, `sync` (`:id` opcional, campo `dir` = `upload`/`download`
para forçar uma direção), `history:<id>`, `restore:<id>:<rev>`, `detect`,
`timeline`, `set-auto:<id>`.

A mesma função (`api_dispatch`) serve a UI e a API, então a janela nunca mostra
algo diferente do que a API devolve.

## Interface (React)

Design system em `app/ui/src/index.css` (tokens: superfícies, texto, accent,
estados) e componentes em `app/ui/src/components/`:

`Sidebar` · `TopBar` · `GameCard` · `GameDetails` · `HistoryView` ·
`CloudView` · `SettingsView` · `EmptyState` · `Toast` · `Icon`

- **Biblioteca** — grid de **cards 16:9 preenchidos pela artwork**. O nome fica
  sobre a imagem, com gradiente inferior para legibilidade; o estado é só um
  ícone discreto no canto. Metadados (plataforma · tamanho · último sync) e a
  ação (`Enviar`/`Baixar`) aparecem **no hover**.
- **Detalhes** — painel lateral com a mesma artwork, o "memory card"
  LOCAL → NUVEM, caminhos, processo, versões na nuvem e toggle de auto-sync.
- **Histórico** — linha do tempo agrupada por dia, alimentada pelo journal
  `events.jsonl` (envio, download, restauração, conflito, detecção).
- **Nuvem / Configurações** — destino, intervalo, totais e caminhos dos arquivos.

### Artwork

Três fontes, nesta ordem — nenhuma delas inventa imagem:

1. `coverUrl` no payload do jogo (contrato já aceito; o agente ainda não envia).
2. Cache local: `%LOCALAPPDATA%\SaveSync\artwork\<gameId>.jpg|png|webp`, servido
   ao WebView2 em `https://art.local/`. Basta soltar as capas nessa pasta.
3. Fallback: gradiente escuro de duas camadas (tom derivado do id) + ícone da
   plataforma em marca d'água. Sem iniciais gigantes.

Plataforma vem de heurística sobre o caminho real do save, e os números vêm do
`list`/`timeline`.

## Janela nativa (ListView)

| Botão | O que faz |
|---|---|
| **Detectar jogos** | Varre o manifesto Ludusavi, procura pastas de save que existem neste PC e adiciona as que faltam |
| **Sincronizar agora** | Roda uma passada e mostra o resumo |
| **Atualizar** | Recarrega status sem sincronizar |
| **Abrir pasta** | Abre a pasta do jogo selecionado no Explorer (duplo clique também) |

Fechar a janela **não encerra o agente** — ele continua na bandeja.

## Configuração

`%LOCALAPPDATA%\SaveSync\config.json`

```json
{
  "device_id": "pc-a",
  "interval_sec": 120,
  "remote_path": "C:\\Users\\voce\\Google Drive\\EmuSync_Data",
  "games": [
    {
      "id": "stardew",
      "name": "Stardew Valley",
      "path": "C:\\Users\\voce\\AppData\\Roaming\\StardewValley\\Saves",
      "auto": true
    }
  ]
}
```

- `remote_path`: a pasta que faz o papel de "nuvem". Hoje o transporte é
  **pasta local/rede** (o provedor *SharedFolder* do EmuSync). Transporte por
  `rclone` para Google Drive/Dropbox/OneDrive é a fase 1 —
  ver [`../docs/arquitetura.md`](../docs/arquitetura.md).
- `device_id`: identificador deste dispositivo; entra em `sl`/`lsf` na nuvem.
- Dica: uma pasta do Google Drive/Dropbox/OneDrive já sincronizada pelo cliente
  oficial funciona como nuvem hoje, sem código de OAuth.

## Formato gravado na "nuvem"

**v1 — compatível com EmuSync** (sempre escrito, para os dois apps coexistirem):

```
<remote_path>/
├── game-list.json
├── game-<id>-metadata.json
└── game-<id>.zip
```

**v2 — revisões, conflito e histórico** (ao lado, nunca no lugar do v1):

```
<remote_path>/v2/<id>/
├── head.json          {"revision":4,"parent":3,"device":"pc-a","written_at":"…"}
├── manifest.json      {"digest":"…","files":[{"p","h","s"}]}   ← sha256 por arquivo
├── save.zip
└── history/
    ├── index.json
    └── <rev>-<device>-<stamp>.zip
```

- **Revisão monotônica** por jogo (`head.revision`), com `parent` para rastrear a
  linhagem.
- **Detecção de conflito**: se a nuvem avançou (`head.revision > base_revision`)
  **e** os arquivos locais mudaram desde o último sync, o app **não perde nada**:
  guarda a versão local em `%LOCALAPPDATA%\SaveSync\conflicts\<id>-<data>.zip`,
  avisa na bandeja e publica a nova revisão em cima.
- **Histórico**: antes de sobrescrever `save.zip`, a versão anterior é copiada
  para `history/` (cópia remota→remoto, sem re-upload). Retenção de 10.

```bat
savesync-cli.exe --history stardew      :: lista as revisoes
savesync-cli.exe --restore stardew 3    :: volta para a rev 3 e republica
```

Limite conhecido do v2: o histórico guarda **o zip inteiro por revisão** (sem
dedup por blob). Dedup e delta por arquivo ficam para quando o formato virar
`blobs/<sha256>` — o manifesto já tem os hashes necessários.

## Detecção (Ludusavi)

`tools/make-manifest.mjs` converte o `manifest.yaml` (17 MB, 30 mil jogos) num
índice binário de 1,76 MB, que o agente mapeia em memória (`CreateFileMapping`),
sem carregar nada no heap. Ficam apenas entradas resolvíveis sem varredura de
store:

- suportados: `<home>`, `<winAppData>`, `<winLocalAppData>`, `<winDocuments>`,
  `<winPublic>`, `<winProgramData>`, `<winDir>`, `<osUserName>`
- descartados: `<base>`, `<root>`, `<storeUserId>`, `<xdg*>` (exigem scanner de
  Steam/GOG/Epic — próxima fase)

Resultado nesta máquina: 13.905 jogos indexados, **21.109 caminhos**, 10 jogos
reais detectados em ~1,7 s (≈5 s na primeira execução, com cache de disco frio).
A varredura é I/O-bound (21 mil `GetFileAttributesW`).

## Estado atual

Funciona ponta a ponta: upload, download, decisão de sincronização, ZIP
compatível, bandeja, janela nativa, detecção Ludusavi com nomes de processo,
transporte pasta e rclone, ciclo de vida (pull/push por processo), lançador com pull garantido e formato
v2 com revisões, conflito explícito e histórico.

Ainda não existe: OAuth embutido (usa o do rclone), scanner de stores para
`<base>`, dedup por blob no histórico, autostart.

## Estrutura

```
app/
├── build.bat
├── app.rc                  ícone embutido no exe
├── assets/savesync.ico     logo pack (ico, png, svg)
├── data/manifest.bin       índice Ludusavi (gerado)
├── vendor/                 miniz (zip/deflate) + jsmn (JSON)
└── src/
    ├── main.c       bandeja, menu, timer, modo CLI, lançador
    ├── ui.c         janela + ListView
    ├── guard.c      vigia de ciclo de vida (pull/push por processo)
    ├── process.c    snapshot de processos (Toolhelp32)
    ├── transport.c  pasta ou rclone
    ├── manifest.c   índice Ludusavi, placeholders, detecção
    ├── sync.c       config, estado na nuvem, decisão, upload/download
    ├── zip.c        criar/extrair ZIP, mtime forçado
    ├── v2.c         revisões, manifesto sha256, conflito, histórico
    ├── sha256.c     hash de arquivo (FIPS 180-4)
    ├── json.c       leitura e escrita JSON
    ├── jsmn_impl.c  TU única do jsmn
    └── util.c       log, UTF-8, FILETIME/ISO-8601, processos, arquivos
```

## Licença

**GPL-3.0** — ver [`../LICENSE`](../LICENSE).

Atribuições: formato de dados e ideias de sincronização inspirados no
[EmuSync](https://github.com/emu-sync/EmuSync) (GPL-3.0); detecção baseada no
[Ludusavi manifest](https://github.com/mtkennerly/ludusavi-manifest) (MIT);
`miniz` (MIT/domínio público); `jsmn` (MIT).
