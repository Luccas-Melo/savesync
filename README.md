# SaveSync

Sincronização de saves de jogos (emuladores/portados) para a nuvem, com detecção automática,
histórico/restauração de versões e atualização automática.

## Estrutura

- `app/src` — agente C (backend, sincronização, nuvem via rclone/Google Drive, UI WebView2)
- `app/ui` — interface React (Vite)
- `app/distribution` — instalador (`Install-SaveSync.ps1`)
- `docs/` — notas de arquitetura e evolução

## Build

```bat
cd app
build.bat
```

Gera `app/build/savesync.exe`, `savesync-cli.exe` e `app/build/webui`.
Apague `%LOCALAPPDATA%\SaveSync\webview2` após rebuild e rode o exe.

Pacote para distribuição/atualização: `SaveSync-release.zip` (contém `SHA256SUMS.txt`).

## Atualização automática

O app consulta `https://api.github.com/repos/Luccas-Melo/savesync/releases/latest`
e, se houver versão nova, baixa o `.zip`, confere o hash e substitui a instalação
(reinicia sozinho). Para isso a release precisa existir no GitHub.

> Repositório privado: o app não envia token, então a checagem automática só funciona
> com o repositório **público**. Mantendo privado, use *Atualizar → Instalar arquivo .zip*.

## Licença

Ver `LICENSE`.