# SaveSync

Sincronização automática dos saves de jogos (emuladores e portados) para a nuvem,
com detecção automática dos arquivos, histórico com versões, restauração quando algo
der errado e atualização em silêncio do próprio aplicativo.

![Tela principal do SaveSync](docs/screenshots/main.png)

## O que é

O SaveSync acompanha as pastas de salvamento dos seus jogos, sobe as alterações para
a nuvem (Google Drive via rclone) e mantém um histórico de versões. Se um save for
corrompido ou você quiser voltar atrás, é só restaurar a versão desejada — sem precisar
de backup manual.

- **Detecção automática**: enxerga saves de emuladores/portados comuns e pode ser
  configurado para pastas próprias.
- **Nuvem**: Google Drive (via rclone). Você conecta uma vez e o app cuida do resto.
- **Histórico e restauração**: cada sync gera uma versão; veja o histórico e traga de
  volta qualquer versão anterior.
- **Atualização automática**: o app busca as novas versões no GitHub e instala sozinho
  (conferindo o hash do pacote), reiniciando quando termine.
- **Abertura rápida**: a inspeção dos saves fica em cache (por 12h e invalidada quando
  algo muda), então abrir o app não reescaneia tudo a cada vez.

## Instalar

Baixe o instalador mais recente na página de
[Releases](https://github.com/Luccas-Melo/savesync/releases) e execute:

- `SaveSync-Setup-0.1.X.exe` — instalador (Inno Setup). Instala em
  `%LOCALAPPDATA%\Programs\SaveSync\app` e abre o app.

Ou, extraindo o `SaveSync-release-0.1.X.zip`, rode `Instalar ou atualizar.bat`
(esse script confere o `SHA256SUMS.txt`, faz backup da versão anterior e cria atalhos).

O app é portátil dentro da pasta de instalação; não precisa de administração.

## Usar

1. **Conecte a nuvem**: em Configurações, linke a conta Google (o rclone pede o login
   uma vez). Sem nuvem o app funciona em local, mas a cópia segura é a nuvem.
2. **Detecção**: o app procura saves automaticamente. Se algo não aparecer, use
   *Detectar* ou cadastre a pasta do save manualmente.
3. **Sincronizar**: o app envia as alterações para a nuvem. Você pode sincronizar um
   jogo por vez ou todos.
4. **Histórico / restaurar**: abra um jogo, veja as versões na nuvem e restaure a que
   quiser (com confirmação).
5. **Configurações**: ali estão a conexão, a nuvem, a versão do SaveSync e os botões
   *Verificar atualizações* / *Atualizar agora*.

### Atalhos e comportamento

- Abrir o app e, se nada mudou nos saves, ele volta rápido (cache de inspeção).
- A nuvem só é consultada de novo quando algo mudou ou ao forçar.
- O app pode iniciar com o Windows (autostart) e ficar na bandeja.

## Compilar a partir do código

Requisitos: Windows, Visual Studio Build Tools (MSVC) e Node.js.

```bat
cd app
build.bat
```

Isso gera `app/build/savesync.exe`, `savesync-cli.exe` e `app/build/webui`
(a interface React compilada). Apague `%LOCALAPPDATA%\SaveSync\webview2` depois de
rebuild se a interface não atualizar.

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

Ver `LICENSE`. Catálogo de títulos (TITLEDB) com licença própria, incluído no pacote.