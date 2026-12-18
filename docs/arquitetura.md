# Arquitetura: SaveSync — reimplementação nativa do EmuSync

Meta: **mesmo resultado prático com ~1% do peso**. Sem Electron, sem .NET, sem
serviço, sem HTTP local — um único `.exe`.

---

## 1. Escolha da stack (por que C, e não Tauri/Rust/Go)

| Opção | Tamanho do app | RAM em idle (privada) | Cross-platform | Esforço de UI |
|---|---|---|---|---|
| **C11 + Win32** (escolhida) | **~429 KB** | **~1,7 MB** | Windows hoje; núcleo portátil | alto (mas pouca UI) |
| Rust + `native-windows-gui` | ~1-2 MB | ~3-5 MB | Windows | médio |
| Rust + `egui`/`eframe` | ~3-6 MB | ~20-40 MB (contexto GPU) | Linux/Win/Mac | médio |
| Rust + `slint` | ~2-4 MB | ~10-20 MB | Linux/Win/Mac | baixo |
| Go + `systray` + Win32 | ~8-12 MB | ~10-15 MB | Linux/Win/Mac | médio |
| Tauri (Rust + WebView2) | ~3-8 MB + WebView2 | ~30-80 MB com janela | Linux/Win/Mac | baixo |
| Electron (EmuSync hoje) | ~180 MB + Chromium | ~200-400 MB | sim | baixo |

Decisão: **C11 + Win32**, porque:

1. O app é **agente de bandeja**, não editor de imagem. A UI é uma lista e três
   formulários — não compensa carregar um motor de renderização.
2. Zero runtime = zero atualização de runtime, zero CVE de framework, e o app
   **inicia em milissegundos**.
3. O trabalho pesado (zip) já tem biblioteca em C de domínio público (`miniz`).
4. O EmuSync é GPL-3.0; C não piora nada em licença.

O custo aceito: **UI nativa dá mais trabalho** que React, e o binário é
**Windows-only**. Se o Steam Deck virar requisito de primeira classe, o caminho
é manter o núcleo (já é C puro) e escrever uma casca GTK/X11 — o único código a
portar são `util.c`, `process.c` e `zip.c`.

> Se a prioridade for "rodar em Deck amanhã", a resposta muda para **Go** ou
> **Rust + slint**. Não é o caso agora.

---

## 2. O truque que mantém o binário pequeno: rclone como transporte

Autenticação OAuth2 de Google Drive/Dropbox/OneDrive + TLS + retry + upload
resumível é **90% do peso** de um app como esse (é por isso que as implementações
`IStorageProvider` do EmuSync somam milhares de linhas).

Em vez de embutir isso em C, o SaveSync **chama o `rclone.exe`** como processo
filho:

```
savesync.exe  →  rclone copyto  <staging>  <remote:>/EmuSync_Data/<arquivo>
```

- `rclone` cobre 70+ provedores, OAuth, token refresh, retry e progresso.
- Ele fica **fora** do nosso binário: não conta em tamanho nem em RAM idle.
- O transporte é configurável: `folder` (pasta/rede, sem dependência) ou
  `rclone` (nuvem de verdade), implementado em `src/transport.c`.
- Como o `copyto` é por arquivo, já existe **delta** — só o ZIP do jogo alterado
  sobe. Isso resolve a limitação #3 do EmuSync.
- Exit code `3` do rclone ("não encontrado") é distinguido de erro real, então
  "arquivo ainda não existe na nuvem" não vira falha.
- O processo roda com `CREATE_NO_WINDOW`; stdout/stderr vão para um arquivo
  temporário, resumido no log quando algo falha.

Tudo acima do transporte (estado, metadata, upload/download) fala apenas nomes de
arquivo — trocar de transporte não toca no motor de sincronização.

---

## 3. O que está construído (e medido)

`app/` — app funcional, compila com MSVC, sem dependências.

```
app/
├── build.bat              build sem CMake, sem NuGet
├── app.rc                 ícone embutido (logo pack)
├── assets/                savesync.ico + PNGs + SVG
├── data/manifest.bin      índice Ludusavi (2,15 MB, gerado)
├── vendor/
│   ├── miniz.c/.h         deflate + zip (domínio público/MIT)
│   └── jsmn.h             tokenizer JSON (MIT)
└── src/
    ├── main.c             bandeja, menu, timer, CLI, lançador
    ├── ui.c               janela nativa + ListView (comctl32)
    ├── guard.c            vigia de ciclo de vida (pull/push por processo)
    ├── process.c          snapshot de processos (Toolhelp32)
    ├── transport.c        pasta ou rclone (copyto por arquivo)
    ├── manifest.c         índice Ludusavi mapeado em memória + detecção
    ├── sync.c             config, estado na nuvem, decisão, upload/download
    ├── zip.c              criar/extrair ZIP (via miniz)
    ├── json.c             leitura (jsmn) + escrita
    ├── util.c             log, encodings, FILETIME/ISO-8601, processos, arquivos
    └── jsmn_impl.c        TU única da implementação jsmn
```

### Medições reais (nesta máquina, build release `/O2 /MT`)

| Métrica | Valor |
|---|---|
| `savesync.exe` (bandeja + UI + ícone) | **501.248 bytes (489 KB)** |
| `savesync-cli.exe` (ferramenta) | 407.040 bytes (398 KB) |
| WebView2 com a janela aberta | +6 processos, **~177 MB** |
| WebView2 com a janela fechada | **0** (processos encerrados — medido) |
| `WebView2Loader.dll` ao lado do exe | 190 KB |
| Memória privada, agente ocioso | **1,72 MB** |
| Memória privada, janela aberta | **2,72 MB** |
| Working set, agente ocioso | 8,8 – 9,5 MB |
| CPU após 6 s ocioso | 0,03 s |
| Threads / handles | 4 / 132 |
| Módulos carregados | só o próprio .exe (nenhuma DLL de runtime) |
| Dependências instaladas | nenhuma (rclone é opcional, externo) |
| Índice de detecção | 13.905 jogos / 21.109 caminhos / 12.713 processos em 2,15 MB |

> Working set inclui páginas compartilhadas de `kernel32/user32/gdi32/shell32`.
> O número que importa para "quanto esse app me custa" é a memória **privada**.

### Funcionalidades já validadas ponta a ponta

- [x] Bandeja do Windows, instância única, menu, notificações, ícone próprio
- [x] Config `%LOCALAPPDATA%\SaveSync\config.json`
- [x] Varredura recursiva de save (mtime máximo, bytes, nº de arquivos)
- [x] ZIP real (compatível com `Expand-Archive`/`ZipArchive`), extração com
      **mtime forçado** — inclusive lendo ZIPs feitos pelo EmuSync (separador `\`)
- [x] Leitura/escrita de `game-list.json` e `game-<id>-metadata.json` no
      **formato exato do EmuSync** (preserva entradas de jogos que não gerencia)
- [x] Decisão upload/download/in-sync com a mesma regra do original
- [x] Ciclo de dois dispositivos: A envia → B baixa (SHA-256 idêntico) → B altera
      → A recebe a alteração
- [x] **Detecção Ludusavi**: `manifest.yaml` (17 MB, 30k jogos) → índice binário
      de 2,15 MB mapeado em memória; 13.905 jogos detectáveis, 21.109 caminhos,
      12.713 nomes de processo; achou 10 jogos reais nesta máquina
- [x] **Janela nativa** (ListView + botões): jogo, status, processo, pasta
- [x] **Transporte rclone**: `copyto` por arquivo, exit-code 3 tratado como
      "não existe", processo oculto, stderr no log, probe de conexão — testado
      com upload, download (hash idêntico), segunda passada "em dia" e falha de
      binário ausente
- [x] **Ciclo de vida**: vigia de processo a cada 2 s (pull ao abrir, push 5 s
      após fechar) + lançador `--launch` com pull garantido antes do processo
      subir. Validado com um processo real: nuvem mais nova → save atualizado ao
      abrir → gravação → push ao encerrar → outro dispositivo vê a nova versão
- [x] CLI: `--init --add --status --detect [--add] --launch --set-exe --rclone`
- [x] Log em arquivo, proteção contra config inválido (não sobrescreve)

### Ainda **não** existe

OAuth embutido (usa o do rclone), scanner de stores para `<base>`/`<storeUserId>`,
histórico/restauração, autostart, backup local rotativo.

---

## 3.1 Ciclo de vida por processo (fase 5)

Duas formas de cumprir a promessa "o save está certo quando o jogo abre":

**Vigia (bandeja).** Timer de 2 s que tira um snapshot de processos via
`Toolhelp32` (~1 ms para ~230 processos, sem WMI). O nome do processo vem do
`launch` do manifesto Ludusavi, então detectar o jogo já arma o vigia.

- processo aparece e a nuvem é mais nova → `sync_one(download)`
- processo some → espera 5 s (o jogo precisa fechar os handles) → `sync_one(auto)`

Custo: ~2 KB de estado por jogo, nenhuma thread extra (roda no timer do agente).

**Lançador (garantido).** `--launch <id> "<jogo.exe>" [args]` sincroniza e só
então cria o processo. É a única forma de garantir o save atualizado *antes* do
primeiro acesso do jogo — com o vigia existe uma janela de até 2 s depois do
processo subir.

Limite honesto: o vigia não intercepta o `CreateProcess` do jogo. Interceptação
real exigiria um shim de launcher na Steam/Epic (ou hook de `NtCreateUserProcess`,
caro e frágil). O lançador resolve isso de forma explícita e portátil.

---

## 3.2 Front-end React + WebView2 (fase 8, implementado)

A UI principal roda em **React dentro do WebView2**. A janela nativa Win32
continua existindo como fallback para máquinas sem o runtime.

Decisão de arquitetura: o React **não fala HTTP**. O host C++ (`src/webui.cpp`)
mapeia a pasta `build/webui` para `https://app.local` com
`SetVirtualHostNameToFolderMapping` (nada de servidor local) e expõe a ponte:

```
React  --chrome.webview.postMessage({token, cmd})-->  webui.cpp
       <--PostWebMessageAsJson(reply)---------------  api_dispatch()
```

É a **mesma** `api_dispatch` que atende o named pipe. Consequência prática: a
janela, a CLI e (futuro) o plugin de Decky enxergam exatamente os mesmos dados,
e não existe uma segunda implementação para divergir.

O token é injetado no documento com `AddScriptToExecuteOnDocumentCreated`, então
um processo local aleatório continua sem poder dirigir o agente.

### Custo medido (nesta máquina)

| | Janela nativa | WebView2 + React |
|---|---|---|
| exe | 489 KB | 489 KB + 224 KB de bundle (70 KB gzip) |
| RAM com a janela aberta | +1 MB | **+6 processos, ~177 MB** |
| RAM depois de fechar | +0 | **0** — os processos do WebView2 são encerrados |
| Agente ocioso (sempre) | ~1,7 MB | ~1,7 MB |
| Tempo de abrir | instantâneo | ~1 s |

O número de 177 MB é maior que o esperado para uma página desse tamanho: é o
custo de commit do Chromium (pré-alocação, GPU, utilitários). Por isso a janela
**destrói** o WebView2 no fechamento em vez de escondê-la — a diferença medida foi
de 6 processos para 0 em 6 segundos.

Trade-off aceito: a UI só é cara enquanto está aberta, e a iteração de tela passa
a ser em JSX/CSS em vez de código Win32.
## 4. Formato v2 — implementado

O v1 não detecta conflito porque a "versão" é um mtime. O v2 resolve com
revisões e hashes, e **convive** com o v1 (que continua sendo escrito para o
EmuSync e para builds antigas):

```
<remote>/
├── game-list.json  game-<id>-metadata.json  game-<id>.zip     ← v1 (compat)
└── v2/<gameId>/
    ├── head.json                  {"revision":4,"parent":3,"device":"pc-a","written_at":"…"}
    ├── manifest.json              {"digest":"…","files":[{"p","h","s"}]}  ← sha256 por arquivo
    ├── save.zip
    └── history/
        ├── index.json
        └── <rev>-<device>-<stamp>.zip
```

Regras implementadas:

- **Revisão monotônica** (`head.revision`), com `parent` para a linhagem.
- **Conflito**: `head.revision > base_revision` **e** digest local ≠ digest do
  último sync ⇒ nada é perdido: a versão local vai para
  `%LOCALAPPDATA%\SaveSync\conflicts\<id>-<data>.zip`, o usuário é notificado e a
  nova revisão é publicada em cima (a versão da nuvem já está no histórico).
- **Histórico sem re-upload**: antes de sobrescrever `save.zip`, a versão anterior
  é copiada remoto→remoto para `history/`. Retenção de 10.
- **Restauração**: `--restore <id> <rev>` extrai a revisão e republica como nova
  revisão (nunca reescreve o passado).

Custo: 1 upload por sync (igual ao v1) + 1 cópia remota. O hash de cada arquivo
custa uma leitura completa do save no upload — para 158 MB isso é ~0,3 s.

Ainda em aberto: dedup/delta real por blob (`blobs/<sha256>`) e ZIP64. O
manifesto já tem os hashes, então virar blob-store é incremental.

`manifest.json`:

```json
{
  "game_id": "stardew",
  "revision": 42,
  "written_by": "pc-a",
  "written_at": "2026-10-28T14:07:23.520Z",
  "parent": 41,
  "files": [
    { "path": "profile1.dat", "sha256": "a1b2…", "size": 204800, "mtime": "…Z" }
  ]
}
```

Isso habilita, de uma vez: conflito **detectado** (dois `head` com o mesmo
`parent`), delta por arquivo, dedup entre saves, histórico real na nuvem e
restauração por ponto no tempo.

**Migração**: ler v1 se existir, importar para v2, e espelhar em v1 enquanto o
usuário quiser coexistir com o EmuSync original.

---

## 5. Roadmap

| Fase | Entrega | Estado |
|---|---|---|
| 0 | Protótipo: bandeja, scan, zip, transporte pasta, formato v1 | **feito** |
| 1 | Transporte rclone (probe, exit codes, log de erro) | **feito** |
| 2 | Detecção automática (manifesto Ludusavi → índice binário) | **feito** |
| 3 | UI: janela nativa com lista de jogos, status, botões | **feito** |
| 4 | Ícone/identidade visual (logo pack embutido) | **feito** |
| 5 | Ciclo de vida: pull ao abrir, push ao fechar + lançador | **feito** |
| 6 | Formato v2: revisões, sha256 por arquivo, conflito, histórico e restore | **feito** |
| 7 | Scanner de stores (Steam/GOG/Epic) para resolver `<base>` | pendente |
| 7.5 | API local (`--api`, named pipe + token, mesmos comandos da UI) | **feito** |
| 8 | Janela WebView2 + React consumindo a API local | **feito** |
| 9 | Autostart, agendador, instalador 1 MB | pendente |
| 10 | Casca Linux/GTK para Steam Deck (opcional) | pendente |

---

## 6. Licença — decidido: GPL-3.0

O EmuSync é **GPL-3.0**, e o SaveSync adota a mesma licença
([`LICENSE`](../LICENSE)).

- **Ler** o código para entender o formato e reimplementar comportamento é uso
  legítimo. Formato de dados e ideias não são protegidos por copyright.
- O código aqui é autoral e não copia trechos do EmuSync, mas foi escrito
  **olhando** o original — daí a escolha de distribuir sob GPL-3.0.
- Quem receber o binário tem direito ao código-fonte correspondente.
- Atribuições mantidas em `app/README.md`: EmuSync, Ludusavi manifest (MIT),
  miniz, jsmn.

---

## 7. Riscos conhecidos

| Risco | Mitigação |
|---|---|
| ZIP64 (>4 GB por save) | miniz suporta ZIP64; o código usa o caminho simples — habilitar na fase 6 |
| Caminhos > 260 chars | usar prefixo `\\?\` em `util.c` |
| Save aberto durante o zip | já mitigado: push espera 5 s + retry |
| Antivírus/SmartScreen em exe sem assinatura | assinar ou distribuir via `winget`/portable |
| Dois dispositivos sincronizando o mesmo jogo | lock por `head.json` com revision (v2) |
| Jogo abre e lê o save antes do pull | usar `--launch` (pull garantido) |
| Windows-only | núcleo portátil; casca GTK na fase 10 |
