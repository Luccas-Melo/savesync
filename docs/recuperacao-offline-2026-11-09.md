# SaveSync — recuperação offline — 09/11/2026

## Como usar
Abra os detalhes do jogo e confira as cópias locais preservadas. A lista inclui pastas anteriores e ZIPs de conflitos reconhecidos daquele jogo. O modo padrão é Somente neste PC (offline). Confira os arquivos adicionados, removidos e alterados antes de confirmar Recuperar neste PC.

A recuperação não consulta o destino nem publica arquivos na nuvem. A pasta atual é preservada antes da substituição e o ZIP de origem permanece intacto. Outras rotinas do aplicativo, como a verificação de conexão, podem consultar o destino independentemente.

Depois da recuperação, o jogo fica marcado como Recuperado neste PC. Sua sincronização automática, comum e forçada fica bloqueada, inclusive após reiniciar. Quando o destino estiver disponível, use Atualizar comparação nos detalhes e confirme se deseja usar o save local ou o da nuvem. A proteção só é removida após o sucesso da decisão. Também é possível publicar pela primeira vez num destino vazio, após essa comparação explícita.

O modo Recuperar e publicar na nuvem continua disponível para cópias locais; o histórico da nuvem continua exigindo acesso ao destino.

## Proteções
A confirmação usa uma prévia temporária de dez minutos, vinculada ao jogo, pasta e conteúdo. Mudanças locais, ZIP adulterado, caminhos inseguros e jogo em execução impedem a substituição. Se não for possível persistir a proteção contra sincronização, a recuperação é recusada antes de modificar os saves. Falhas posteriores mantêm a proteção por segurança. A escolha de publicação valida novamente a revisão remota para recusar decisões desatualizadas.

A lista aceita os nomes atuais e antigos dos ZIPs já preservados pelo SaveSync em sua pasta de conflitos. Não há importação de ZIP externo arbitrário nesta etapa. São exibidas até 64 cópias combinadas; a comparação mostra até 100 arquivos, mantendo os totais completos. Operações aguardam uma tarefa do agente que já esteja em andamento.

## Validação
Build Windows x64 e frontend concluídos. Treze grupos de testes offline verificaram autenticação, validação dos pedidos, falha de persistência, pastas e ZIPs, destino indisponível sem chamadas do fluxo de recuperação, bloqueio de sincronização forçada, reinício e intervalo real do agente, revisão desatualizada, primeira publicação, arquivos corrompidos e interface em 1366 e 700 px.

Também passaram nove testes da API, dez de conflitos, dezesseis de restauração, seis de correções visuais e cinco da central de sincronização, com dados isolados. As correções anteriores da biblioteca, bandeja, conexão inicial, visibilidade de progresso e janela centralizada estão incluídas.

Os testes reproduzíveis estão em app/tests/test-offline-recovery.cjs e app/tests/build-offline-tests.cjs. Compile primeiro o app e a fixture. SAVESYNC_TEST_WORKSPACE define a pasta de evidências; SAVESYNC_OFFLINE_RCLONE pode apontar para a fixture; SAVESYNC_PLAYWRIGHT_MODULE habilita a verificação de interface.

## Pacote
Encerre a versão anterior por Sair na bandeja, extraia todo o ZIP e abra Abrir SaveSync.bat. Configuração, autorização e dados pessoais continuam no perfil Windows e não são incluídos no pacote. O rclone é opcional e não está incluído. Preserve webui, WebView2Loader.dll, manifest.bin e portable-games.json junto dos executáveis.

A regressão isolada do Google Drive também passou em 34 grupos, incluindo transferência retomável, integridade, histórico e restauração pelo motor completo. Lint do frontend sem erros ou avisos.
