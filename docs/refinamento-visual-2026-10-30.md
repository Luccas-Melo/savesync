# SaveSync — refinamento visual e UX

Implementado em 30/10/2026 sobre a interface existente. O projeto local está atualizado em `C:\Users\Luccas\Documents\savesync`.

## 1. Arquivos modificados

O trabalho ficou no frontend React, nos assets de marca consumidos por ele e na documentação. A lista completa de arquivos está ao final deste relatório. Os executáveis e os arquivos de frontend em `app/build` foram regenerados pelo build existente.

Nenhum arquivo C/C++ do backend, regra de sincronização, contrato de armazenamento, dependência, framework ou script de build foi alterado nesta rodada. `app.rc` continua apontando para `assets/savesync.ico`: o build recompilou esse recurso com o ícone atual do projeto.

## 2. Componentes criados

- `GameArtwork`: separa carregamento, candidatos de artwork, cache da sessão e fallback.
- `SyncStatus` e `Tooltip`: estado compartilhado entre cards, drawer e Nuvem; tooltip também acessível pelo teclado.
- `GameGrid`, `FilterTabs` e `SortMenu`: grid e controles da biblioteca.
- `useDialog`: foco inicial, retenção de foco, Escape, bloqueio de interação com o fundo e retorno ao elemento anterior.
- `library.js`: seletores de apresentação, contagens, filtros, classificação por emulador e preferência de ordenação.
- CSS separado por componente/área, substituindo o arquivo central com estilos de toda a aplicação.

## 3. Componentes refinados

`Sidebar`, `TopBar`, `GameCard`, `GameDetails`, `Views`, `Toast` e `Icon`, com integração preservada no `App`.

## 4. Alterações visuais

- Mesma estrutura: sidebar esquerda, biblioteca, header com busca/filtros e drawer à direita.
- Nova marca consumida a partir do ICO atual do projeto, sem recriar o desenho ou baixar logos. Sidebar sem tagline e sem fundo colorido acrescentado; favicon atualizado.
- Paleta neutra dark, accent `#55BAAF`, CTA com fundo sólido e texto escuro; indicador ativo interno de 3 px.
- Cards cinematográficos 16:9 maiores, artwork ocupando toda a superfície, overlay inferior e títulos com até duas linhas.
- Ícone de status circular, sem aparência de checkbox; metadata e ações aparecem no hover ou foco por teclado.
- Microinterações discretas e respeito a movimento reduzido.
- Fallback neutro com ícone e identificação real de plataforma/emulador; sem iniciais gigantes. O hover do fallback foi corrigido após inspeção visual para não disputar espaço com o título.
- Drawer de 420 px, adaptável à janela, com campos locais e da nuvem separados; lista de versões sem quebra indevida de colunas.
- Histórico como timeline; Nuvem com destino, dispositivo e última sincronização real, sem cards de métricas; Configurações agrupadas em Geral, Nuvem e sincronização, Avançado.

## 5. Funcionalidades de UX adicionadas

- Filtros Todos, Pendentes, PC, Emuladores e plataformas efetivamente presentes, com contagens derivadas da biblioteca recebida.
- Pendentes usa os estados reais que pedem envio, download ou configuração; não transforma eventos antigos de conflito em conflitos ativos.
- Ordenação por nome, última sincronização, pendências e plataforma, persistida localmente.
- Ações contextuais Enviar/Baixar; sincronização automática de direção quando o estado não determina uma direção.
- Cópia do caminho do save com feedback de sucesso/erro.
- Drawer e detecção com foco por teclado, Escape e restauração de foco.
- Feedback success/warning/error/info, loading indeterminado, tratamento de falhas e botão de reconexão.
- Cache de candidatos de artwork na sessão, reutilização de objetos dos jogos e componentes memoizados; lazy loading e decodificação assíncrona das imagens. O cache HTTP persistente já fornecido pelo WebView2 continua sendo usado.
- Formulário diferencia alterações não salvas do destino já salvo; teste do destino desabilitado enquanto houver edições pendentes.

## 6. Limitações respeitadas

- A API atual fornece tamanho e quantidade de arquivos locais e data da última sincronização. Ela não fornece tamanho da nuvem nem data de modificação local independentes: esses valores não foram inventados ou copiados de outro campo.
- Eventos históricos de conflito não comprovam conflito atual. O componente suporta um estado/flag atual explícito, mas não cria esse estado no backend. Os eventos antigos continuam no Histórico e podem ser mencionados no drawer.
- Abrir pasta não foi acrescentado ao drawer, porque não há comando correspondente no contrato atual da bridge. Copiar caminho foi implementado e testado.
- Não existem assets específicos de emuladores no conjunto usado pela interface; o fallback usa ícone genérico coerente com os metadados reais.
- Não foi criado serviço novo para baixar artwork. Permanecem as mesmas origens Steam e cache local; falhas conhecidas são memorizadas durante a sessão.
- A arquitetura de I/O e as limitações distribuídas do sincronizador permanecem as existentes. Não houve teste com uma nuvem rclone real nesta rodada de frontend.
- Lint terminou com código 0 e um aviso remanescente da inicialização da bridge em effect; sem erros. A produção não recebeu dependências de QA.

## 7. Funcionalidades preservadas e validação

A revisão visual usou os 10 jogos reais da biblioteca, sem inserir jogos, capas, tamanhos ou datas para compor as capturas. Para evitar escritas automáticas durante a inspeção, a configuração da sessão foi copiada, com auto-sync desativado e intervalo ampliado apenas nessa cópia. A configuração original não foi editada.

| Área de renderização | Colunas | Resultado |
| --- | ---: | --- |
| 1920 × 1080 | 5, antes 7 | Cards de aproximadamente 321 × 181 px |
| 1600 × 900 | 4 | Sem overflow horizontal |
| 1366 × 768 | 4 | Título longo e drawer conferidos |
| 900 × 700 | 2 | Sidebar compacta e controles acessíveis |
| 700 × 620 | 2 | Sem esmagar os cards |
| 480 × 760 | 1 | Busca, filtros, ordenação e scroll acessíveis |
| 3440 × 1440 | 5 | Conteúdo limitado; cards não crescem indefinidamente |

Também foram verificados hover, fallback Dolphin/FIFA 14, busca vazia e reset, filtro de emuladores, pendentes, persistência de ordenação, tooltips, navegação, abertura/fechamento do drawer, Escape, retenção e retorno de foco. Não ocorreram erros de JavaScript nos testes renderizados.

O executável Windows recompilado foi aberto e inspecionado com o controle de aplicativos do Windows, na janela normal e maximizada. A identidade da janela, biblioteca e drawer foram conferidos; Escape e retorno à janela reduzida também foram exercitados.

**7 cenários de ações da interface passaram usando a API real:**

1. Alteração em cópia de save real gerou pendência e foi enviada pela ação contextual do card.
2. Copiar caminho foi confirmado pela leitura do clipboard.
3. Download explícito manteve o conteúdo esperado e as cópias de recuperação.
4. Histórico e restore confirmado repuseram o conteúdo original da cópia.
5. Sincronizar tudo concluiu com o feedback correto.
6. Detecção executou o manifesto real e o diálogo fechou por Escape.
7. ZIPs temporariamente indisponíveis na nuvem de teste geraram toast de erro, sem anunciar sucesso nem perder o save local.

Esses cenários de escrita usaram cópias de Bomb Rush Cyberfunk e Muse Dash e uma nuvem separada dentro de `work/visual-session/functional`. Nenhuma ação de upload/download/restore desses testes apontou para os saves ou a nuvem originais.

**Regressão adicional:** os 13 testes existentes de sync/restore/CLI e os 9 de API passaram com os executáveis finais. Build release do frontend e dos executáveis concluído. As instâncias e servidores usados para testar foram encerrados.

Preservados: detecção, adição de jogos, busca, navegação, sincronização individual e geral, direções upload/download, histórico, restore, auto-sync por jogo, configuração, probe, autostart, API/CLI e origens das artworks. Os testes não alteraram autostart ou as preferências da instalação real.

## 8. Backend

**Nenhuma alteração foi necessária no backend ou nas regras de negócio.** As correções desta rodada são de apresentação, consumo dos dados existentes, acessibilidade e interação.

As capturas anexas são da interface renderizada com a biblioteca real por meio de um adaptador de QA conectado à API local. Esse adaptador e o iniciador de testes não fazem parte do aplicativo nem do pacote distribuído. A inspeção adicional do executável nativo foi feita separadamente.

## Uso do pacote atualizado

Extraia todos os arquivos de `SaveSync-UX-2026-10-30.zip` e abra `Abrir SaveSync.bat`. O executável sem argumentos continua sendo o agente na bandeja. Não substitua somente o EXE: o frontend `webui/` deve ser atualizado junto.

## Lista de arquivos desta rodada

- `app/README.md`
- `app/ui/index.html`
- `app/ui/public/brand-mark.png`
- `app/ui/public/favicon.ico`
- `app/ui/src/App.css`
- `app/ui/src/App.jsx`
- `app/ui/src/components/Feedback.css`
- `app/ui/src/components/FilterTabs.jsx`
- `app/ui/src/components/GameArtwork.jsx`
- `app/ui/src/components/GameCard.css`
- `app/ui/src/components/GameCard.jsx`
- `app/ui/src/components/GameDetails.css`
- `app/ui/src/components/GameDetails.jsx`
- `app/ui/src/components/GameGrid.jsx`
- `app/ui/src/components/Icon.jsx`
- `app/ui/src/components/Sidebar.css`
- `app/ui/src/components/Sidebar.jsx`
- `app/ui/src/components/SortMenu.jsx`
- `app/ui/src/components/SyncStatus.jsx`
- `app/ui/src/components/Toast.jsx`
- `app/ui/src/components/Tooltip.jsx`
- `app/ui/src/components/TopBar.css`
- `app/ui/src/components/TopBar.jsx`
- `app/ui/src/components/Views.css`
- `app/ui/src/components/Views.jsx`
- `app/ui/src/hooks/useDialog.js`
- `app/ui/src/index.css`
- `app/ui/src/lib.js`
- `app/ui/src/library.js`
- `docs/refinamento-visual-2026-10-30.md`
