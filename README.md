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

> O repositório é **público**, então o app detecta as releases sem precisar de token.
> Para instalar/manual, use *Atualizar → Instalar arquivo .zip*.

## Publicação

Gerar build + pacote + publicar release numa passada (build, zip com SHA256SUMS e release no GitHub):

```bat
publicar-release.bat
rem usa a versão do código (app\src\api.c); opcional: publicar-release.bat 0.1.2
```

Usa `app\distribution\Pacote-release.ps1` e `app\distribution\Publicar-release.ps1`
(e precisa de `gh` opcional ou `GH_TOKEN`/git credential GitHub).

## Instalador

O pacote `SaveSync-release-X.Y.Z.zip` já inclui o instalador (`Install-SaveSync.ps1` +
`Instalar ou atualizar.bat`): extraia o zip e clique em "Instalar ou atualizar.bat".
Ele confere o SHA256SUMS, faz backup da versão anterior e cria atalhos.

## Licença

Ver `LICENSE`.