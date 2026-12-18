# SaveSync — central de sincronização e conflitos — 08/11/2026

## Entrega
A central acompanha as operações manuais iniciadas nesta janela: fila por jogo, jogo ativo, contagem real de jogos finalizados, sucesso, falhas e conflitos. Continua disponível ao navegar entre páginas e pode ser recolhida. Na biblioteca, somente o jogo em processamento exibe atividade.

Sincronizar processa os jogos sequencialmente usando o comando individual da API. Assim como o comando coletivo anterior, inclui todos os jogos cadastrados. Cancelar próximos impede os pedidos ainda não iniciados; a operação em andamento termina normalmente. Não interrompe uploads nem restaurações pela metade e não pausa a sincronização automática do agente.

Tentar novamente conserva os resultados da fila e faz uma sincronização normal apenas do jogo que falhou. Uma direção forçada ou escolha de conflito anterior nunca é repetida automaticamente. Falhas de restauração pedem nova seleção e confirmação no histórico.

A comparação de conflitos agora mostra a última alteração dos arquivos locais e os metadados reais da revisão consultada na nuvem: tamanho, data de publicação, dispositivo e revisão. A consulta aproveita o head já lido pela inspeção. A biblioteca inicial continua sem aguardar consulta de rede por jogo. Metadados indisponíveis não são inventados; última sincronização conhecida neste PC recebe rótulo distinto da publicação na nuvem.

A escolha local/nuvem requer confirmação e explica a preservação da versão substituída. O pedido leva a revisão consultada; se ela mudar, o agente recusa a decisão. A opção local arquiva a revisão da nuvem antes de publicar; a opção nuvem conserva a pasta local como cópia de recuperação, além das proteções já existentes para conflitos.

## Validação
- Build Windows x64 e build Vite concluídos. Lint sem avisos.
- Cinco grupos de testes Chromium isolados: fila sequencial, cancelamento, repetição segura, confirmação/revisão esperada e navegação/layout estreito. Sem erros de JavaScript.
- Treze verificações reais de conflitos com CLI/API e saves isolados, incluindo metadados da comparação, decisão obsoleta recusada, decisão atual aplicada, cópias de recuperação, restauração e payload ausente.
- Nove verificações da API: autenticação, histórico, restore, configuração, preferência de auto-sync, falha de rclone e código de erro da CLI.
- Capturas conferidas em 1366 e 700 px. Relatórios e capturas no workspace em outputs/sync-center-2026-11-08.
- Nenhum save pessoal ou autorização Google foi usado nos testes. Não havia instância pessoal aberta ao iniciar os testes nativos.

## Limites desta etapa
A barra mede jogos finalizados, não bytes transferidos. Velocidade, tentativas internas de transporte e percentual em bytes ainda não são expostos pelo agente. A fila é da sessão atual da interface e não engloba tarefas automáticas iniciadas pela bandeja/CLI nem persiste ao fechar o aplicativo. Não há um terceiro fluxo chamado Preservar ambos: as duas escolhas usam as proteções de histórico e recuperação existentes. As limitações de publicação distribuída documentadas em confiabilidade-2026-11-07.md permanecem.

Google Drive, logo, aparência, janela e detecção de ports mantêm as funcionalidades anteriores. Credenciais pessoais não acompanham o pacote.
