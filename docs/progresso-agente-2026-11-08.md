# SaveSync — progresso de transferência e atividade do agente — 08/11/2026

## Entrega
A central mostra a operação atual do agente mesmo quando foi iniciada automaticamente ou pela bandeja. Exibe jogo, etapa e tempo decorrido, além de até oito operações recentes mantidas em memória. Os indicadores dos jogos acompanham a atividade real. Operações manuais da fila continuam com contagem própria de jogos finalizados e cancelamento apenas entre jogos.

O ZIP em transferência recebe uma barra separada, tamanho transferido/total e velocidade média quando há contadores confiáveis. No Google Drive, o upload conta somente bytes confirmados pelo servidor; a conclusão exige tamanho e checksum verificados. Downloads contam bytes efetivamente gravados e continuam sujeitos à verificação de integridade. Na pasta local/rede, os contadores vêm de CopyFileEx, preservando o uso de arquivo temporário e publicação posterior. O progresso é do arquivo ZIP atual, não de toda a operação. Chegar a 100% não equivale a concluir a publicação.

O agente informa tentativas internas de reconexão e intervalos de espera do Google Drive. A velocidade média de upload retomado exclui os bytes confirmados na sessão anterior. Não são exibidos percentual ou velocidade fictícios para rclone, compressão, publicação ou tamanhos desconhecidos.

O comando autenticado sync-progress usa uma trava separada e responde sem esperar pelo mutex da sincronização. Não retorna caminhos locais, tokens, URLs de upload ou credenciais. Atualizações feitas por outras threads são ignoradas. A interface consulta a cada 650 ms quando detecta atividade, a cada 5 s quando ociosa e suspende as consultas enquanto o documento está oculto. Falhas de consulta limpam a indicação anterior para evitar controles bloqueados por dados obsoletos.

## Validação
- Build Windows x64, Vite e lint concluídos, sem erros ou avisos de lint.
- Testes nativos verificaram retomada, velocidade, limites dos contadores, isolamento entre threads, histórico limitado, autenticação, registro real de resultados e resposta enquanto o mutex do motor permanece ocupado.
- Cinco grupos de testes de interface verificaram atividade sem fila manual, bytes e velocidade, reconexão, layout estreito, fases sem percentual, conclusão e indisponibilidade do agente.
- Cinco regressões da central anterior confirmaram fila sequencial, cancelamento seguro, repetição de falhas, confirmação de conflitos e navegação.
- 33 testes do Google Drive com servidor simulado passaram, incluindo contadores de upload/download, interrupção com contagem dos bytes confirmados, retomada após reiniciar, falhas de rede, OAuth, integridade, cópia no servidor e fluxo completo de sync/history/restore.
- Nove regressões da API e treze de conflitos com saves isolados passaram no executável final.
- Captura da interface conferida em 700 px; testes também usam 1366 px.

Os testes usaram dados e credenciais fictícios isolados. Nenhum save pessoal ou autorização Google foi alterado. A autorização real não foi repetida nesta rodada.

## Limites
A lista recente pertence ao processo do agente e reinicia ao encerrá-lo; não é um histórico persistente. Um processo CLI separado tem sua própria telemetria e não aparece automaticamente no agente já aberto. Não há estimativa de tempo restante. O rclone continua com indicação de etapa sem bytes. Detecção de operações automáticas pode levar até o intervalo ocioso de consulta. Transfers pequenas podem terminar entre duas consultas.
As limitações de publicação distribuída descritas em confiabilidade-2026-11-07.md permanecem. O cancelamento não interrompe o arquivo em processamento.

## Repetir testes
Após build.bat: tests/build-progress-tests.cjs e tests/test-progress-native.cjs. Para a interface: tests/test-progress-ui.cjs com SAVESYNC_PLAYWRIGHT_MODULE apontando ao Playwright instalado. SAVESYNC_TEST_WORKSPACE define o diretório de evidências. Os testes da API recusam outra instância do agente para não operar sobre a configuração pessoal.
