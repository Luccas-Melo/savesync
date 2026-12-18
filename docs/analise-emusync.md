# EmuSync — análise do app real (o que ele faz por dentro)

Documento de referência para reconstruir o EmuSync num app nativo leve.
Todos os fatos abaixo têm origem declarada: **REA**, **source maps do build
instalado** ou **código-fonte público**.

- Versão analisada: **1.0.10** (instalada em `C:\Program Files\emusync`)
- Repositório: [emu-sync/EmuSync](https://github.com/emu-sync/EmuSync) — licença **GPL-3.0**
- Analisado em: 2026-10-28

---

## 1. A stack real (o README não conta)

O app instalado **não é** um app .NET com UI Avalonia. São **dois processos**:

| Componente | Tecnologia | O que faz |
|---|---|---|
| `EmuSync.exe` | **Electron 1.0.10** (UI React + MUI) | Só a interface: janela, formulários, listas. Fecha quando a janela fecha. |
| `EmuSyncAgent` | **Serviço Windows** ASP.NET Core (`C:\Program Files (x86)\EmuSync-agent\EmuSync.Agent.exe`) | Todo o trabalho: varredura, zip, upload, agendamento. Exposto em `http://localhost:5353`. |

O processo Electron **não toca em arquivos**. O `main.ts` inteiro (162 linhas) só
cria a janela e registra **dois** handlers IPC:

- `dialog:openDirectory` — seletor de pasta nativo
- `shell:openExternal` — abrir link no navegador

Ou seja: **toda a lógica mora no agente**, e a UI conversa com ele por HTTP local.
A URL base chega ao renderer por `window.electron.apiUrl`.

Projetos do repositório: `EmuSync.Domain`, `EmuSync.Services.Managers`,
`EmuSync.Services.Storage`, `EmuSync.Services.LudusaviImporter`, `EmuSync.Agent`.

### Consequências de peso

- O "app" leve que você quer pode **dispensar o Electron inteiro** e falar
  direto com o formato de dados — ou substituir os dois processos por um só.
- Não existe tray: fechar a janela = `app.quit()`. Quem sincroniza em segundo
  plano é o **serviço**, não o app.
- O agente escuta em `localhost:5353` **sem autenticação** (não há middleware de
  auth nem API key). Qualquer processo local pode chamar a API.

---

## 2. Como eu investiguei

1. **REA 6.8.0** (`npx rea-agents`), análise estática de JavaScript/Electron sobre
   `resources/app.asar` e depois sobre o diretório extraído.
2. **Source maps de produção**: `dist/main/main.js.map` e
   `dist/renderer/renderer.js.map` embarcam `sourcesContent`, isto é, **o
   TypeScript original completo** (120 arquivos do renderer + 3 do main).
3. **Código-fonte público** (GPL-3.0) para o backend .NET, que o asar não contém.

### O limite honesto do REA aqui

O REA **rodou e produziu evidência** (`_analysis/rea-dir.json`): grafo de
**2058 nós / 2318 arestas**, 20.230 nós semânticos, 25.978 relações, com
`authority: shipped-artifact` — ele confirma o que o artefato instalado contém,
não o repositório.

Mas nas duas execuções ele **não terminou a análise do renderer**:

- 1ª: `provider_timeout` no orçamento de 300 s por fonte.
- 2ª (orçamento ampliado): `renderer.js` (2,2 MB minificado) estourou o heap V8
  de 1 GiB do worker (`max_heap_mb`), registrado como *unknown*
  `source-unavailable`.
- Resultado: 14173 `unknowns` e `route_inventory.routes: []`.

Para **este** alvo, os source maps entregam o que o REA perseguia, com fidelidade
maior e sem custo de heap. O REA continua sendo a ferramenta certa quando o alvo
é **fechado** (binário nativo, asar sem mapas, app .NET sem fonte). Aqui ele
serviu como confirmação do artefato e para mapear o processo main.

---

## 3. O contrato na nuvem (é isto que precisa ser compatível)

O provedor é só um "saco de arquivos". O app usa a nuvem **como banco de dados**:
JSONs pequenos + um ZIP por jogo.

### Estrutura

Para **Google Drive / Dropbox / OneDrive**, tudo dentro de uma pasta
`EmuSync_Data/`. Para **SharedFolder** (pasta local/rede), os arquivos ficam
**na raiz** da pasta escolhida (`Path.Combine(details.Path, fileName)`).

```
EmuSync_Data/            (ou a raiz da pasta compartilhada)
├── game-list.json                  → { "games": [ GameMetaData, ... ] }
├── sync-sources.json               → { "syncSources": [ ... ] }  (dispositivos)
├── game-<id>-metadata.json         → GameMetaData do jogo
└── game-<id>.zip                   → pasta de save compactada
```

Nomes vêm de `StorageConstants`: `EmuSync_Data`, `game-{0}-metadata.json`,
`game-{0}.zip`, `game-list.json`, `sync-sources.json`.

### `GameMetaData` — chaves curtas (economia de bytes)

```json
{
  "id":  "stardew",
  "b":   "Stardew Valley",
  "as":  true,
  "sl":  { "<syncSourceId>": "C:\\caminho\\do\\save" },
  "lsf": "pc-a",
  "lst": "2026-10-28T14:07:23.5202509Z",
  "lwt": "2026-10-28T14:05:37.0477246Z",
  "sb":  204830,
  "mlgb": 10
}
```

| chave | significado |
|---|---|
| `id` | id do jogo |
| `b` | nome |
| `as` | auto-sync ligado |
| `sl` | mapa *sync source id → caminho local* (caminhos de **todos** os dispositivos) |
| `lsf` | de qual dispositivo veio o último sync |
| `lst` | quando foi o último sync (UTC, 7 casas decimais) |
| `lwt` | **maior mtime dos arquivos** no momento do sync — é a única "versão" |
| `sb` | bytes ocupados |
| `mlgb` | máximo de backups locais |

`DateTime?` serializado por `System.Text.Json` → `AAAA-MM-DDTHH:MM:SS.fffffffZ`.

**Não existe hash.** A "versão" de um save é um `FILETIME` — o mtime do arquivo
mais recente dentro da pasta. Isso é o coração do algoritmo *e* o seu calcanhar
de Aquiles (ver §5).

### Estado local

`%ProgramData%\.emusync-data\` (Windows) ou `~/.emusync-data/` (Linux):

```
game-backups/<gameId>/backup_<timestamp>.zip + manifest.json
temp-zips/
sync-source.json        (credenciais do provedor)
local-sync-log.log
ludusavi-manifest.json, ludusavi-last-etag.json, ludusavi-cached-scan.json
```

O local fica em **ProgramData** porque o agente roda como serviço.

---

## 4. O algoritmo de sincronização (completo)

`GameSyncManager.DetermineSyncType` — comparação pura de timestamps:

```
1. nuvem nunca sincronizou (lst == null)?
      pasta local existe → UPLOAD, senão → UNKNOWN
2. pasta local não configurada            → UNSET_DIRECTORY
3. pasta local não existe                 → DOWNLOAD
4. mtime_max(local) > lwt(nuvem)          → UPLOAD
5. mtime_max(local) < lwt(nuvem)          → DOWNLOAD
6. iguais                                 → IN_SYNC
```

`mtime_max` = maior `LastWriteTimeUtc` entre os **arquivos** (não pastas), com
recursão (`LocalDataAccessor.ScanDirectory`).

### Upload

1. `ZipArchive(window.…, CompressionLevel.Optimal)` de **toda** a pasta
   (`Directory.GetFiles(..., AllDirectories)`) → `.zip` temporário.
2. Sobe o `.zip` inteiro para `game-<id>.zip`.
3. `lst = UTC now`, `lwt = mtime_max local`, `sb = bytes`.
4. Grava `game-<id>-metadata.json` **e** faz upsert em `game-list.json`.

### Download

1. Baixa `game-<id>.zip` para temporário.
2. Cria backup local do save atual.
3. **`Directory.Delete(outputDirectory, recursive: true)`** — apaga a pasta de save.
4. Extrai.
5. **Força `SetLastWriteTimeUtc(forceLastWriteTime)` em cada arquivo, subpasta e
   na própria pasta**, onde `forceLastWriteTime = lwt` da nuvem.

O passo 5 é o truque central: depois de baixar, o `mtime_max` local passa a ser
**exatamente** o `lwt` da nuvem, então a próxima varredura conclui `IN_SYNC` sem
nenhum arquivo de estado extra.

### Quando o agente roda

`GameSyncWorker`: espera 30 s após o boot e então cicla a cada
`AutoSyncFrequency` (padrão **2 min**, `"0.00:02:00"`). Não há gancho de "jogo
abriu/jogo fechou" — nada de PRE-GAME PULL / POST-GAME PUSH.

---

## 5. Limitações reais (por que o app parece limitado)

Ordenadas por impacto, todas verificadas no código:

1. **Sem hash de conteúdo, só mtime.** Relógio adiantado/atrasado, arquivo
   restaurado por um backup, cópia com mtime preservado, ou fuso diferente →
   decisão errada com perda de save.
2. **Zero resolução de conflito.** Não existe `.conflict`, não existe merge: é
   *last-write-wins* por timestamp. Dois PCs jogando offline = um save morre.
3. **Upload do ZIP completo sempre.** Um save grande re-sobe inteiro a cada
   mudança de 1 byte. Não há delta nem lista de arquivos.
4. **Download apaga a pasta antes de extrair.** Se o ZIP da nuvem estiver velho
   ou corrompido, o save local já foi destruído (só o backup local salva).
5. **Nuvem como "banco" sem transação.** `game-list.json` é
   ler-modificar-escrever sem lock distribuído: dois dispositivos listando ao
   mesmo tempo → um sobrescreve o outro.
6. **Sem histórico real na nuvem.** O backup local é por dispositivo e limitado
   (`mlgb`, padrão 10). Não existe time-machine entre máquinas.
7. **Sem ganchos de ciclo de vida.** Sincroniza por timer, não por jogo.
8. **UI Electron + serviço .NET.** Dois runtimes: ~200-400 MB de RAM com a
   janela aberta, instalador com Chromium inteiro, e a UI **fecha** em vez de
   ir para a bandeja.
9. **API local sem autenticação** em `:5353`.
10. **Só 4 provedores**, todos com OAuth próprio embutido e client IDs fixos no
    `appsettings.json`.

---

## 6. O que vale herdar e o que vale jogar fora

**Herdar (é o que dá compatibilidade e boa UX):**

- O formato `game-list.json` / `game-<id>-metadata.json` / `game-<id>.zip` —
  permite ler a nuvem que os usuários já têm e **coexistir** com o original.
- O conceito de `sl` (caminho por dispositivo) — resolve o problema real de
  "o mesmo jogo em pastas diferentes em cada PC".
- O truque do mtime forçado, se ficarmos no esquema por timestamp.
- O importador Ludusavi (é o que faz o "auto detect" funcionar).
- O backup local antes de sobrescrever.

**Jogar fora:**

- Electron, ASP.NET, HTTP local, `ProgramData`, timers.
- Timestamp como identidade de versão → trocar por **manifesto por arquivo com
  SHA-256** e um `revision` monotônico por dispositivo.
- ZIP monolítico → **sync por arquivo** no caminho quente (rclone copia só o que
  mudou) + ZIP só para snapshots de histórico.

O formato v2 proposto está em [`arquitetura.md`](arquitetura.md).
