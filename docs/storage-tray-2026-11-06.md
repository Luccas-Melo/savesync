# SaveSync — animações, bandeja e organização — 06/11/2026

## Entrega

Animações: a regra global de movimento reduzido podia reduzir animações e transições a 0,01 ms quando o Windows sinalizava essa preferência. Ela agora está vinculada à preferência do SaveSync. Em Configurações → Aparência → Animações da interface há três modos: Completas (padrão), Reduzidas e Seguir Windows. A escolha persiste no perfil da interface. Foram testados movimentos intermediários da sidebar, do destaque do menu e das páginas, inclusive com Windows simulado em movimento reduzido. Spinner, modais e direção das páginas continuam corretos.

Menu da bandeja: os seis comandos originais usam itens desenhados pelo aplicativo, com superfícies, texto, destaque, ícones, altura de 42 px, separadores e tema consistente com o SaveSync. Cor de destaque, tema claro e alto contraste são gravados em interface.json no diretório local do app e lidos ao abrir o menu. A API autenticada valida a cor antes de gravar. O menu mantém navegação e descarte nativos pelo Windows; os IDs e os comandos de abrir janela, sincronizar, status, pasta, logs e sair foram preservados. As rotinas reais de desenho/medição foram renderizadas e inspecionadas em claro e escuro (tray-dark.bmp e tray-light.bmp). Não foi feita uma captura externa do popup da bandeja; a verificação visual foi da renderização GDI usada pelo popup. Referência técnica: https://learn.microsoft.com/en-us/windows/win32/menurc/using-menus

## Organização confirmada pelo usuário

Destino escolhido/
  SaveSync_Data/
    Saves/
      index.json
      <id-do-jogo>/
        save.zip
        metadata.json
      backup/
        <id-do-jogo>/
          save.zip
          head.json
          manifest.json
          history/
            index.json
            <revisões>.zip

As pastas usam os identificadores dos jogos, como o formato v2 anterior. O save atual continua sendo um ZIP; o payload do protocolo de revisões e seu histórico ficam em backup. Não são mais gerados ZIPs ou JSONs soltos na raiz do destino. O índice compartilhado fica em Saves/index.json. Selecionar uma pasta que já se chama SaveSync_Data ou SaveSync_Data/Saves não duplica esses níveis.

A camada de transporte traduz os nomes lógicos usados pelo motor para a nova organização. Leituras ainda consultam o formato anterior quando o objeto novo não existe. A reorganização é executada antes da primeira sincronização ou restauração neste destino, incluindo operações automáticas; uma consulta de status não move arquivos.

Na pasta local/de rede, os objetos reconhecidos são renomeados dentro do mesmo destino, sem sobrescrever arquivos já existentes. Diretórios que redirecionam os caminhos para fora do destino são recusados. Se ocorrer falha parcial, as duas localizações continuam legíveis e a operação pode ser retomada; a escrita é interrompida enquanto houver conflito. Arquivos não pertencentes ao protocolo são mantidos.

No rclone, apenas nomes reconhecidos de arquivos legados são enumerados. A migração usa moveto com --immutable --checksum, recusando modificar um arquivo de destino diferente. O rclone remove a origem após uma transferência bem-sucedida. Depois, rmdirs é usado somente no antigo diretório v2 para retirar pastas vazias, sem apagar arquivos. Fontes: https://rclone.org/commands/rclone_moveto/ e https://rclone.org/docs/#immutable e https://rclone.org/commands/rclone_rmdirs/

Compatibilidade: atualize os outros dispositivos para esta versão antes de sincronizar com o destino reorganizado. Clientes antigos do SaveSync/EmuSync que esperam arquivos soltos não entendem o novo layout. O suporte de leitura legado serve à transição para o novo formato, não à escrita simultânea por versões antigas.

Nenhum destino ou save pessoal foi reorganizado durante o desenvolvimento. A migração real ocorrerá quando esta versão executar uma sincronização ou restore no destino configurado.

## Validação

76 verificações aprovadas: 26 no WebView2 real; 13 de migração; 13 de sync/restore; 9 de API/CLI/configuração; 15 de inicialização e controles da janela. Sem erros JavaScript.

A migração foi testada com backups gerados pelo executável anterior, comparação SHA-256 dos arquivos antes e depois, segundo dispositivo, histórico e restore, colisão de destino, junction, destinos já normalizados, restore direto legado e recusa de alterar o save local diante de conflito. O rclone foi validado com um provedor controlado que opera somente em pastas de teste; nenhum provedor de nuvem real foi acessado nos testes de migração.

Build release dos dois executáveis e frontend concluído. Lint sem erros; permanece o aviso anterior da dependência accent no App.jsx. Evidências nesta pasta: native-results.json, migration-results.json, tray-dark.bmp, tray-light.bmp e capturas da interface. Evidências adicionais: app/tests/test-1793992852742/result.json, C:\Users\Luccas\Documents\savesync\app\tests\api-1793992900479/result.json e outputs/startup-window-2026-11-06/test-results.json.

## Arquivos principais

app/src/transport.c e sync.c; novo tray_menu.c/h; main.c, api.c e build.bat; app/ui/src/App.jsx/CSS e components/Views.jsx. Testes: test-storage-tray.cjs e work/test-storage-migration.cjs; fixtures em work/storage-tray-2026-11-06. Originais em work/storage-tray-2026-11-06/originals na área desta conversa.

O pacote contém executáveis, WebView2Loader, catálogo, frontend, licença e instruções; não contém saves, configuração pessoal, tokens ou provedores de teste. Extraia tudo e abra savesync.exe ou Abrir SaveSync.bat. Feche a versão anterior pela bandeja antes de substituir os arquivos.
