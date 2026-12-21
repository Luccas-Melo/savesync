<div align="center">

<img src="docs/logo.png" width="180" alt="SaveSync">

# SaveSync

**Sincronização automática dos saves de jogos para a nuvem — com histórico de versões,
restauração fácil e atualização automática do próprio aplicativo.**

[![Versão](https://img.shields.io/badge/versão-0.1.5-55BAAF)](https://github.com/Luccas-Melo/savesync/releases)
[![Licença](https://img.shields.io/badge/licença-GPL--3.0-blue)](LICENSE)
[![Plataforma](https://img.shields.io/badge/Plataforma-Windows-0078D7)](#instalar)
[![Downloads](https://img.shields.io/github/downloads/Luccas-Melo/savesync/latest/total)](https://github.com/Luccas-Melo/savesync/releases/latest)

O SaveSync acompanha as pastas de salvamento dos seus jogos (emuladores e portados),
sobe as alterações para a nuvem (Google Drive, via rclone) e mantém um histórico de
versões. Se um save for corrompido ou você quiser voltar atrás, é só restaurar a versão
desejada — sem backup manual. E o próprio app se atualiza sozinho a partir das releases
do GitHub.

</div>

## Tela principal

![Tela principal do SaveSync](docs/screenshots/main.png)

*Interface: biblioteca de jogos, cards com ícones e o painel de detalhes do jogo.*

![Interface do SaveSync com sidebar](docs/screenshot-react.png)

*Interface em React: sidebar à esquerda, grade de jogos, busca/filtros no topo e o
painel de detalhes abrindo à direita.*

## O que é

O SaveSync é um aplicativo para Windows que cuida da parte chata da backup de saves:

- **Detecção automática** — enxerga os saves de emuladores e portados comuns e pode ser
  configurado para pastas próprias.
- **Nuvem** — Google Drive via [rclone](https://rclone.org/). Você conecta a conta uma
  vez e o app cuida do upload/download.
- **Histórico e restauração** — cada sincronização gera uma versão. Você vê o histórico
  e traz de volta qualquer versão anterior, com confirmação antes de sobrescrever.
- **Atualização automática** — o app busca as novas versões no GitHub, confere o hash
  do pacote (`SHA256SUMS.txt`) e instala sozinho, reiniciando quando termina.
- **Abertura rápida** — a inspeção dos saves fica em cache (12h, invalidada quando algo
  muda), então abrir o app não reescaneia tudo a cada vez.

## Como funciona

1. Você conecta a conta Google em **Configurações** (o rclone pede o login uma vez).
   Sem nuvem o app funciona em local, mas a cópia segura é a nuvem.
2. O app procura os saves automaticamente. Se algo não aparecer, use **Detectar** ou
   cadastre a pasta do save manualmente.
3. Ao sincronizar (um jogo ou todos), o app envia as alterações para a nuvem e cria uma
   versão.
4. Para voltar atrás, abra o jogo, veja as versões na nuvem e restaure a que quiser.

A nuvem só é consultada de novo quando algo mudou ou ao forçar. O app pode iniciar com
o Windows (autostart) e ficar na bandeja.

## Instalar

Baixe o instalador mais recente na página de
[Releases](https://github.com/Luccas-Melo/savesync/releases) e execute:

- `SaveSync-Setup-0.1.5.exe` — instalador (Inno Setup). Instala em
  `%LOCALAPPDATA%\Programs\SaveSync\app` e abre o app.
- `SaveSync-release-0.1.5.zip` — pacote portable. Extraia e rode
  `Instalar ou atualizar.bat` (confere o `SHA256SUMS.txt`, faz backup da versão
  anterior e cria atalhos).

O app é portátil dentro da pasta de instalação e não precisa de administração.

## Usar

1. **Conecte a nuvem** — em Configurações, linke a conta Google (o rclone pede o login
   uma vez).
2. **Detecção** — o app procura saves automaticamente; cadastre pastas manualmente
   se precisar.
3. **Sincronizar** — envie as alterações para a nuvem (um jogo ou todos).
4. **Histórico / restaurar** — abra um jogo, veja as versões na nuvem e restaure a que
   quiser (com confirmação).
5. **Configurações** — conexão, nuvem, versão do SaveSync e os botões
   **Verificar atualizações** / **Atualizar agora**.

## Requisitos

- Windows 10 ou 11 (64 bits).
- [WebView2](https://developer.microsoft.com/microsoft-edge/webview2/) (já vem na
  maioria das instalações; o instalador cuida disso).
- Conta Google para sincronizar à nuvem (opcional para uso local).

## Compilar a partir do código

Requisitos: Windows, Visual Studio Build Tools (MSVC) e Node.js.

```bat
cd app
build.bat
```

Isso gera `app/build/savesync.exe`, `savesync-cli.exe` e `app/build/webui` (a interface
React compilada). Apague `%LOCALAPPDATA%\SaveSync\webview2` depois de rebuild se a
interface não atualizar.

Estrutura:

- `app/src` — agente C (backend: detecção, sync com rclone/Google Drive, UI via
  WebView2, atualização, cache de inspeção).
- `app/ui` — interface React (Vite).
- `app/distribution` — instalador Inno (`SaveSync.iss`) e scripts de pacote/publicação.
- `docs/` — notas de arquitetura e evolução.

## Publicar uma versão

```bat
publicar-release.bat
```

Builda, gera o pacote com `SHA256SUMS.txt` (LF, sem BOM) e publica a release no GitHub.
Opcional: `publicar-release.bat 0.1.6`. O app atualiza a partir dessas releases
(repositório público, sem token).

## Licença

Distribuído sob a [GNU General Public License v3.0](LICENSE). Você pode usar, modificar
e redistribuir conforme os termos da GPL.

## Créditos

- Sync com nuvem via [rclone](https://rclone.org/) e Google Drive.
- Interface em [React](https://react.dev/) + Vite, renderizada no [WebView2](https://developer.microsoft.com/microsoft-edge/webview2/).
- Backend em C11 + Win32. Compatível com o formato de dados do
  [EmuSync](https://github.com/emu-sync/EmuSync).
- Logos e ícones do projeto.