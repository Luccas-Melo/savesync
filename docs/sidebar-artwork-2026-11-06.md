# SaveSync — barra, sidebar, animações e capas — 06/11/2026

A barra voltou ao visual compacto de 32px dentro da área principal, com cores e espaçamentos anteriores. Os controles de janela e o duplo clique continuam usando as correções nativas da rodada anterior. O botão Fechar fica junto à borda direita.

A sidebar possui botão de recolher/expandir, com navegação por ícones, nomes acessíveis e preferência persistida nesta instalação. Em janelas menores, começa recolhida quando ainda não existe preferência.

Corrigidas duas causas distintas das animações: nomes globais de keyframes conflitavam no spinner, e a entrada lateral do modal sobrescrevia seu translate vertical de centralização. Agora o modal preserva a altura durante toda a entrada, e o spinner gira no próprio centro. A logo inicial acompanha a barra de 32px.

As imagens existentes continuam prioritárias. Quando os endereços antigos falham, a interface consulta o endereço real retornado pela Steam. Jogos sem identificação Steam podem obter descrição e capa da Wikipédia em português ou inglês, somente com título correspondente e contexto de jogo/emulador. A origem é exibida, sem inventar datas, estúdios ou imagens. Não há alteração automática do nome, Steam ID ou caminho de save configurado.

Validado FIFA 14 com capa vertical e descrição da Wikipédia: https://pt.wikipedia.org/wiki/FIFA_14
Validado LEGO Batman: Legacy of the Dark Knight, Steam ID 2215200, com dados e imagem atuais da loja: https://store.steampowered.com/app/2215200/LEGO_Batman_Legacy_of_the_Dark_Knight/

As consultas são assíncronas, usam cache em disco por 24 horas e preservam a última resposta válida quando o provedor fica indisponível. As consultas de jogos diferentes não ficam serializadas por uma trava global. A pesquisa complementar tem orçamento limitado de tempo e não bloqueia a abertura da biblioteca. Não é possível garantir imagem para todo título inexistente ou ambíguo; nesses casos o app mantém o fallback e os saves acessíveis.

Durante a regressão, encontrado e removido um trecho anterior que apagava imediatamente o backup local após restaurar. A pasta anterior agora permanece ao lado do save, com sufixo .savesync-backup, conforme o contrato do restore. Nenhum save original foi usado para operações de sincronização ou restore.

## Validação

Build release dos dois executáveis concluído. Lint sem erros; permanece um aviso já existente de dependência accent no App.jsx.

18 verificações passaram no WebView2 real, incluindo sidebar e persistência, metadados dos dois jogos, carregamento real das capas, centro do spinner em quatro ângulos, centro do modal durante quatro momentos da animação, configuração, histórico e restore. Sem erros JavaScript. Evidências native-results.json, fifa-14.png e lego-batman.png.

13 verificações de sync/restore passaram após corrigir a preservação do backup, incluindo Unicode, exclusões, revisão exata, sincronização após restore e ZIP corrompido. Evidência app/tests/test-1793988093590/result.json.

O teste test-startup-window.cjs foi ajustado apenas nas expectativas visuais correspondentes à barra restaurada (32px e fundo de superfície). Mantém os testes reais de maximizar/restaurar/fechar no Windows e de não bloquear a biblioteca com destino lento. Consulte outputs/startup-window-2026-11-06/test-results.json para o resultado atual.

## Arquivos principais

app/ui/src/App.jsx e App.css; components/Sidebar.jsx/CSS, TitleBar.css, Icon.jsx, GameArtwork.jsx, GameDetails.jsx, GameProfileInfo.jsx, GameSuggestionAutocomplete.css; hooks/useGameInfo.js e useDialog.js; index.css e index.html; app/src/gameinfo.cpp/h, api.c, webui.cpp e zip.c.

Novos testes: app/tests/test-sidebar-artwork.cjs. Originais preservados em work/sidebar-artwork-2026-11-06/originals na área desta conversa.

O ZIP contém apenas executáveis, WebView2Loader, catálogo, frontend, licença e instruções. Não inclui saves, configuração pessoal nem os provedores falsos dos testes.
