# SaveSync — correções visuais e abertura — 09/11/2026

## Correções
- Biblioteca: removido o limite de 1680 px somente da grade de jogos. A grade ocupa toda a largura útil tanto com a sidebar expandida quanto compactada, mantendo colunas responsivas, espaçamentos e alinhamento. A última linha parcial continua com cards da mesma largura das outras linhas.
- Bandeja: o popup usa uma única superfície visual com buffer. Os botões nativos continuam disponíveis para acessibilidade e comandos, mas não desenham novamente por cima do quadro do popup. A animação usa RDW_NOCHILDREN e RDW_NOERASE; os filhos não são invalidados por cada quadro. O teste demonstrou que apenas InvalidateRect ainda invalidava os filhos, portanto a exclusão foi explícita. Fonte, cores, tamanho, ícones, hover e cantos do design existente foram preservados.
- Progresso: botão Ocultar no painel e preferência Mostrar painel de progresso em Aparência, persistida no perfil da interface. O painel oculto vira um botão Mostrar progresso; a atividade continua e os próximos itens da fila ainda podem ser cancelados por esse controle compacto. Fechar a central concluída também a oculta, evitando que o histórico do agente a faça reaparecer imediatamente. A preferência não pausa sincronização nem interfere nos saves.
- Conexão: a verificação real do destino é iniciada após carregar a biblioteca rápida, sem aguardar resposta para mostrar o aplicativo. O estado fica no App, compartilhado entre sidebar e Nuvem; mudar de página não reinicia nem perde a verificação. A mudança do destino salvo inicia outra verificação, pedidos simultâneos iguais são agrupados e respostas antigas não substituem o estado de um destino mais recente. Falhas e repetição manual permanecem visíveis. Um destino ainda não configurado continua precisando de configuração.
- Configurações: removida a seção Avançado com caminhos de configuração, logs e token da API. As opções funcionais foram preservadas; logs e pasta de dados continuam acessíveis na bandeja.
- Janela: a criação sem moldura não usa mais CW_USEDEFAULT, que deixava o popup na origem. Novas janelas recebem tamanho e posição explícitos no monitor selecionado pelo cursor. O padrão é 1440 × 900 em 100%, escalado pelo DPI e limitado a 90% da área útil. A janela é centralizada antes de aparecer. O modo alternativo nativo também usa esse cálculo. Uma janela já aberta continua respeitando a posição e o tamanho que o usuário escolheu.

## Validação
Build Windows x64 e Vite concluídos; lint sem erros ou avisos.

Seis grupos de testes de interface com 13 jogos fictícios verificaram preenchimento da grade entre 700 e 2560 px, sidebar nos dois modos, ausência de overflow, ocultação persistente sem interromper atividade, configuração de exibição, remoção dos dados técnicos, verificação de conexão não bloqueante, reutilização do estado ao navegar, falha e repetição manual.

O teste nativo comparou a invalidação de controle dos seis botões com zero invalidações durante 24 quadros do caminho corrigido. Conferiu pixels estáveis, ausência de pintura duplicada, textos acessíveis, navegação até Sair e despacho dos comandos. Quatro casos de cálculo cobriram área útil, coordenadas negativas, DPI alto e monitor menor.

O executável real foi aberto com perfil e destino vazios de teste: janela WebView2 medida em x=240, y=90, largura=1440 e altura=900, centralizada na área útil 1920 × 1080 do monitor disponível. Monitores negativos e outros DPIs foram verificados nos cálculos, não em hardware adicional.

Também passaram cinco regressões da central de sincronização, nove da API e dezesseis de restauração/recuperação com dados isolados. Os testes foram salvos em app/tests/test-visual-fixes-ui.cjs, app/tests/build-visual-tests.cjs, app/tests/test-visual-fixes-native.cjs e app/tests/fixtures/visual-native-driver.c. SAVESYNC_TEST_WORKSPACE define a pasta de evidências; o teste da interface usa SAVESYNC_PLAYWRIGHT_MODULE.

Nenhum save pessoal foi usado ou substituído, e a conta Google real não foi reconectada. A conexão da interface foi simulada para verificar os estados; a verificação real passa pelo comando probe já existente do transporte escolhido. O teste da bandeja usou um popup isolado, sem acionar os comandos da instância pessoal.

## Utilização
Saia da versão anterior pela bandeja antes de abrir o pacote novo. Extraia todos os arquivos e abra Abrir SaveSync.bat. A ocultação do painel está disponível no próprio painel e em Configurações > Aparência. A mudança visual não altera destino, autorização ou jogos cadastrados.

As limitações de sincronização distribuída, restauração e detecção descritas nos relatórios anteriores continuam aplicáveis. Não foram acrescentadas novas rotinas de varredura na abertura; a verificação do destino é assíncrona e não realiza uma sincronização de saves por conta própria.
