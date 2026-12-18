# SaveSync — inicialização, ícones e barra de janela — 06/11/2026

Alterações aplicadas no projeto C:/Users/Luccas/Documents/savesync. A identidade visual, a logo, as artworks, a biblioteca e a página de jogo na Nuvem foram preservadas.

## Correções visuais

- Ícones pequenos passaram a ter no mínimo 18 px; ações principais usam 20 px, navegação lateral 22 px e indicadores dos cards 20 px dentro de uma área de 32 px. O traço dos ícones menores também foi reforçado.
- Os títulos dos filtros agora têm 15 px, e os contadores 13 px. Busca e ordenação receberam ícones e espaçamento compatíveis.
- Adicionar, Adição rápida e Sincronizar estão em um grupo próprio, alinhado à direita. Quando falta largura, o grupo muda de linha e permanece alinhado à direita. Nenhuma ação principal fica escondida nas janelas testadas.
- A barra personalizada ocupa a largura completa da janela. Não há padding à direita do botão Fechar. Os botões usam SVGs consistentes, com áreas de 48×36 px.
- O fundo da barra acompanha o fundo do app, sem a faixa cinza ou borda CSS separada. A área não cliente nativa também foi removida para eliminar a faixa de moldura.
- O duplo clique maximiza/restaura a janela. O botão correspondente alterna entre os ícones e nomes Maximizar e Restaurar janela conforme o estado real do Windows.
- A maximização usa a área de trabalho informada pelo monitor, e não dimensões fixas. A barra permanece disponível com um drawer/modal aberto.

## Causa e correção da demora

Antes, a primeira chamada list fazia a biblioteca esperar pela varredura de cada pasta, leitura do destino e, quando aplicável, hashes dos arquivos. Ela era executada de forma síncrona na thread da janela. Atualizações periódicas repetiam esse trabalho.

Agora:

1. library devolve uma cópia em memória da configuração persistida, sem varrer pastas, calcular hashes ou consultar a nuvem. A cópia é publicada somente após uma gravação bem-sucedida.
2. A biblioteca é desenhada imediatamente após essa resposta. Imagens, informações e verificações são carregadas separadamente. Antes da confirmação, não são fabricados tamanhos, contagens de arquivos ou estados de sincronização.
3. inspect-game atualiza os jogos em segundo plano, um por vez na fila da interface. A leitura e o hash locais ocorrem fora do bloqueio do mecanismo de sincronização. O acesso ao destino continua protegido para preservar os arquivos temporários e as operações existentes.
4. As consultas da interface são processadas em workers; as conexões da API local também não precisam aguardar a conclusão de uma única consulta lenta. ping e library permanecem responsivos.
5. As verificações de apresentação são reaproveitadas por até 10 minutos enquanto a janela permanece aberta. Sincronizar/restaurar um jogo invalida o resultado desse jogo; sincronizar todos invalida os resultados necessários. Alterações só de preferência e atualização periódica da tela não disparam uma nova leitura completa de todos os jogos.
6. A sincronização e a restauração continuam fazendo suas próprias verificações reais. O cache de apresentação não decide o que sobrescrever.

A API list mantém seu comportamento detalhado anterior para compatibilidade. Integrações que precisam de listagem imediata podem usar library e obter os detalhes separadamente com inspect-game. Alterações externas no arquivo de configuração continuam exigindo reiniciar o agente, como no fluxo anterior.

## Carregamento apenas com a logo

Os skeletons de cards foram removidos. A logo existente é mostrada em três fases, sem sobreposição visível: pintura inicial da janela enquanto o WebView2 nasce; HTML inicial antes do JavaScript; tela React enquanto a configuração chega. A barra de janela permanece disponível quando o React está ativo. Não há porcentagem de progresso simulada.

## Medições da versão final

Cenário controlado com nomes/identificações dos jogos cadastrados, arquivos de teste isolados e um executável de teste que demora 1,6 s por leitura e retorna arquivo ausente. Nenhum destino real de nuvem foi usado nesse cenário.

| Medida | Resultado observado |
| --- | --- |
| Consulta rápida library | 1 ms |
| library enquanto a consulta detalhada aguarda o destino lento | 3 ms |
| Consulta detalhada anterior list, apenas um jogo nesse destino | 3319 ms |
| Biblioteca visível no executável com perfil novo do WebView2 | 10,40 s |
| Biblioteca visível na reabertura com o perfil existente | 2,92 s |
| Pedido/resposta da biblioteca dentro da primeira página | 15,1 ms |
| Pedido/resposta da biblioteca na reabertura | 13,9 ms |

O tempo de criar/iniciar o WebView2 ainda depende do perfil, do disco e da carga do Windows. Os números acima são medições deste teste; não são uma promessa de tempo fixo para qualquer máquina. A mudança comprovada é que a abertura e a resposta da janela deixaram de depender da leitura completa dos saves e do destino. A logo já está preparada para a espera anterior ao JavaScript.

## Validação

- 15 verificações de inicialização/janela: autenticação, ausência de IO de nuvem na listagem rápida, consultas concorrentes, logo isolada, logo antes do JavaScript, biblioteca antes do fim das inspeções, ícones/filtros, alinhamento à direita, moldura sem faixa extra, duplo clique real, maximizar/restaurar, funcionamento com drawer aberto, fechar mantendo bandeja e reabertura.
- Resoluções 1920×1080, 1600×900, 1366×768, 900×700 e 700×760. Nenhum overflow horizontal encontrado; ações à direita em todas elas.
- 13 regressões de sincronização/restore, 9 de API/CLI, 18 de cadastro/adição rápida e 13 da página de jogo/controles também passaram nesta rodada.
- Build release de savesync.exe e savesync-cli.exe concluído. Teste com WebView2 real confirmou que cliente e janela têm as mesmas dimensões, sem moldura superior extra, e que maximizar usa as dimensões da área útil do monitor.
- Nenhum erro JavaScript capturado nos testes. O lint termina sem erros, com o aviso anterior do efeito de tema relacionado a accent.
- A configuração real foi comparada byte a byte ao fim dos testes. Não foram aplicadas operações de sync/restore aos saves reais; testes funcionais usaram cópias e destinos privados.

O arraste físico e o redimensionamento pelos cantos não foram automatizados: o helper de controle de janelas retornou timeout após as tentativas de recuperação. Duplo clique, botões, limites de maximização, fechamento e comportamento do drawer foram verificados no executável, pela ponte da própria aplicação.

## Arquivos principais

- app/src/api.c e api.h: snapshot da configuração, library/inspect-game, API concorrente e health check sem espera pelo sync.
- app/src/sync.c: notificação do snapshot somente após cfg_save bem-sucedido; a lógica de decisão e transferência de saves não foi alterada.
- app/src/webui.cpp: despacho em segundo plano, moldura/área útil, estado real da janela e pintura inicial da logo.
- app/ui/index.html: logo inicial independente do JavaScript.
- app/ui/src/App.jsx, App.css e lib.js: abertura progressiva, cache, fila de verificações, logo e barra acima dos modais.
- app/ui/src/components/TitleBar.jsx/CSS, TopBar.jsx/CSS, Icon.jsx e Select.jsx/CSS: ícones maiores, filtros e ações, controles de janela.
- app/tests/test-startup-window.cjs e fixtures/slow-rclone.c/build-slow-fixture.bat: teste reproduzível de destino lento e janela. Os adaptadores dos testes de cadastro e Nuvem foram atualizados para os novos comandos de leitura.

Originais dos arquivos alterados: work/startup-window-2026-11-06/originals na área desta conversa. Evidências: test-results.json, logo-carregamento.png, logo-antes-react.png, biblioteca-*.png, janela-normal.png, janela-maximizada.png e package-results.json.

Para repetir o cenário lento, compile fixtures/build-slow-fixture.bat e aponte SAVESYNC_SLOW_FIXTURE para o executável gerado. O teste também aceita SAVESYNC_TEST_WORKSPACE e SAVESYNC_PLAYWRIGHT_MODULE. O helper lento não é incluído no pacote de produção.
