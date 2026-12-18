# SaveSync — prévia de restauração e recuperação local — 08/11/2026

## Entrega
O histórico agora prepara uma comparação antes de restaurar: arquivos que serão adicionados, alterados, removidos e mantidos, quantidades e tamanhos atual/final. A lista exibe até 100 alterações, preservando os totais completos. A comparação é de conteúdo, com SHA-256 por arquivo, e não apenas de tamanho ou data. O ZIP é inspecionado sem extrair arquivos na pasta dos saves.

A nova seção Cópias locais de recuperação lista até 64 pastas encontradas ao lado da pasta configurada, com o padrão exato criado por SaveSync: <pasta>.savesync-backup-<pid>-<contador>. A data exibida é a última alteração da pasta preservada, e não uma data de criação inventada. Conferir prepara a mesma comparação; Recuperar e publicar conserva a pasta atual e publica a escolha como uma nova revisão na nuvem. As cópias anteriores não são apagadas.

A confirmação é de uso único, com chave aleatória de 256 bits, validade de dez minutos e vínculo ao jogo, caminho, destino, revisão atual da nuvem, conteúdo local e SHA-256 do ZIP preparado. Mudanças detectadas exigem outra prévia. O backend verifica o processo do jogo, inclusive para a restauração legada. A pasta é substituída por extração em estágio, preservando o conteúdo anterior, conforme o mecanismo existente.

Se o save for restaurado neste PC e a publicação posterior falhar, a resposta informa esse resultado parcial; a central mantém a falha visível e os detalhes/cópias são atualizados. A pasta anterior permanece recuperável. Não é anunciado sucesso total nesse caso.

Prévia e recuperação requerem autenticação da API. O cliente não pode fornecer caminhos arbitrários de recuperação; a seleção deve corresponder à enumeração do próprio jogo. São recusados caminhos com reparse points, entradas ZIP inválidas, traversal, aliases incompatíveis com Windows e arquivos duplicados por nome. Os limites existentes de arquivo e manifesto continuam aplicáveis.

Os caches preparados são descartados ao cancelar, concluir ou preparar outra prévia. Caches órfãos são limpos somente quando o nome segue o padrão próprio e o processo dono não está mais ativo. O nome temporário foi encurtado depois que a regressão do Drive revelou um limite de caminho durante o download; a chave completa de confirmação foi mantida.

## Validação
- Build Windows x64 e Vite concluídos; lint sem erros ou avisos.
- 16 grupos de testes reais com dados isolados: autenticação, comparação correta e sem substituição durante a prévia, limite de 100 linhas com totais completos, limpeza restrita de órfãos, invalidação por mudanças locais/remotas/destino/caminho, jogo aberto, ZIP adulterado, traversal, uso único, recuperação local, falha parcial de publicação e interface conectada à API em 1366 e 700 px.
- 34 testes de Google Drive com servidor e credenciais fictícios passaram. Incluem o novo fluxo preparado de restauração e recuperação através do agente, além de sync/history/restore, OAuth, upload retomável, integridade, falhas de rede e cópia no servidor.
- Regressões anteriores passaram: 9 verificações da API, 13 de conflitos e 5 grupos da central e do progresso da interface.
- Testes mantidos em app/tests/test-restore-preview.cjs e app/tests/test-drive-reliability.cjs. SAVESYNC_TEST_WORKSPACE define o local das evidências; SAVESYNC_PLAYWRIGHT_MODULE habilita a verificação de interface.

Nenhum save pessoal foi utilizado ou substituído. A conta Google real não foi reconectada durante os testes. Credenciais pessoais não acompanham o pacote.

## Limites
Este fluxo restaura e publica: exige destino acessível com uma revisão atual existente. Não é uma recuperação offline. A seção local cobre as pastas .savesync-backup-*; os ZIPs da pasta AppData/SaveSync/conflicts ainda não possuem importação nesta tela. Os totais incluem arquivos regulares monitorados; pastas vazias e links não são contabilizados como arquivos. A enumeração é limitada a 64 cópias encontradas.

A prévia preparada pertence ao processo do agente e não sobrevive a reinício. A CLI legada --restore continua disponível sem a comparação visual; a interface usa restore-preview/restore-apply/restore-discard/recovery-list. A publicação entre computadores continua sujeita às limitações do protocolo distribuído descritas em confiabilidade-2026-11-07.md. O jogo precisa permanecer fechado durante a operação.

A identidade visual, logo do Google Drive, personalizações, barra de janela, detecção existente, fila e progresso foram preservados.
