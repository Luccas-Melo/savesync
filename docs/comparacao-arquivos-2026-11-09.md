# SaveSync — comparação de conflitos por arquivo — 09/11/2026

## Como usar
Abra os detalhes de um jogo em conflito e clique em Comparar arquivos. A consulta compara o conteúdo local com a revisão v2 atualmente publicada no destino. O botão Atualizar arquivos refaz a consulta. O mesmo painel fica disponível no detalhe da Nuvem e em recuperações locais que aguardam uma decisão de sincronização.

O resumo mostra dispositivo, tamanho total, quantidade de arquivos e revisão de cada lado. A lista distingue Conteúdo diferente, Só neste PC e Só na nuvem. Mesmo tamanho não significa igualdade: os hashes dos conteúdos são comparados. Busca e filtro usam o select do design existente. Até 100 diferenças são exibidas, com totais completos e aviso de que os filtros se aplicam aos itens mostrados. Arquivos iguais aparecem no total, sem ocupar linhas na lista.

Cada linha mostra tamanho local/remoto, distinguindo arquivo vazio de arquivo ausente, e a data de alteração local quando disponível. A data da nuvem é a publicação da revisão, não a data de alteração de cada arquivo. O formato atual dos backups não preserva uma data confiável por arquivo na nuvem; essa informação não é inventada.

A consulta é opcional e só começa pelo botão, podendo baixar temporariamente o ZIP remoto. Não substitui saves, publica revisões ou modifica o histórico. A cópia temporária é removida ao terminar. A listagem perde validade visual quando mudam o jogo, sua revisão/estatísticas conhecidas ou o destino selecionado.

## Confirmação e limites
Usar save local e Usar save da nuvem continuam escolhendo uma versão completa; não há mistura automática de arquivos de formatos desconhecidos. A confirmação e a validação da revisão remota permanecem no fluxo existente. Se a comparação encontrar uma revisão diferente dos detalhes, mostra um aviso para atualizar as informações antes da escolha.

A comparação é um retrato do momento da consulta, não um bloqueio de edição do jogo ou uma confirmação vinculada ao hash local. Depois de editar saves, use Atualizar arquivos antes de confirmar. Enquanto a consulta ocorre, os hashes locais e os dados da revisão são verificados novamente para recusar alterações no meio da leitura. As limitações de concorrência entre máquinas do transporte continuam existindo; não há transação distribuída.

Um destino sem revisão v2 é identificado como Sem revisão publicada; a comparação não apresenta backups legados sem revisão como se fossem uma revisão atual. Erros de transporte não são tratados como nuvem vazia. ZIP, manifesto e totais publicados precisam ser consistentes antes de mostrar as diferenças. As validações de ZIP, caminhos e autenticação das versões anteriores são mantidas.

## Validação e segurança
A bateria dedicada está em app/tests/test-conflict-comparison.cjs. A fixture app/tests/fixtures/comparison-rclone.c simula um provedor somente de leitura e pausa o download para testar alterações concorrentes. Compile por app/tests/build-comparison-tests.cjs; SAVESYNC_TEST_WORKSPACE define onde ficam as evidências e SAVESYNC_PLAYWRIGHT_MODULE habilita a interface com Chromium.

Os testes verificam autenticação, preservação dos saves/estado/nuvem, hashes diferentes com tamanho igual, arquivos exclusivos/iguais/vazios, dispositivos e datas reais, erro de transporte, ZIP ausente/corrompido/malicioso, digest/totais inconsistentes, limite de 100 diferenças, destino novo, alterações durante o transporte, remoção do cache, filtros/busca, layout em 1366 e 700 px e recusa da confirmação após mudança da revisão.

O executor run-security-checks.cjs inclui a nova bateria. O teste do Google Drive simulado também consulta a comparação pelo motor completo. Nenhum teste usa seus saves ou a autorização Google real. Esta rodada não garante ausência de vulnerabilidades.

## Atualização
Use Sair na bandeja na versão anterior, extraia todo o pacote e abra Abrir SaveSync.bat. As configurações, perfis pessoais e credenciais continuam no perfil Windows. Credenciais pessoais não são incluídas na distribuição. Os arquivos webui, manifestos e loader WebView2 devem permanecer junto dos executáveis.

Resultado final: 12 grupos dedicados à comparação aprovados, com interface em 1366 e 700 px. Bateria integrada aprovada, incluindo segurança, perfis pessoais, detecção, API, conflitos, restauração e recuperação offline. Os 34 grupos do Google Drive simulado passaram, incluindo consulta de comparação pelo motor completo. Build Windows x64/frontend e lint concluídos; npm audit sem avisos conhecidos nesta execução. As seis regressões visuais anteriores também passaram.
