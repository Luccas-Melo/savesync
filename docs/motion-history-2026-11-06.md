# SaveSync — movimento, histórico e emuladores — 06/11/2026

## Entrega

Cantos da janela: aplicada a preferência nativa DWMWCP_ROUND com DWMWA_WINDOW_CORNER_PREFERENCE no DWM, sem alterar o comportamento da moldura, redimensionamento e botões. No Windows 11, o sistema controla o arredondamento e mantém o comportamento normal ao maximizar. Sistemas anteriores ignoram o atributo não suportado. A consulta de leitura ao DWM do processo testado retornou HRESULT 0 e preferência 2. Referência oficial: https://learn.microsoft.com/en-us/windows/apps/desktop/modernize/ui/apply-rounded-corners

Histórico: cada atividade de um jogo mostra uma miniatura ao lado do nome, mantendo também o ícone de envio, download, restore ou conflito. As miniaturas usam o mesmo resolvedor de imagens da biblioteca, com deduplicação de consultas e cache. Eventos sem jogo e jogos removidos mantêm um fallback acessível.

Sidebar: a largura passa suavemente de 212 a 72 pixels. Logo, rótulos e botão acompanham a transição. O destaque de seleção desliza verticalmente até a opção ativa. Navegação por teclado, nomes acessíveis e preferência de recolhimento continuam disponíveis.

Páginas: avançar na ordem Biblioteca → Histórico → Nuvem → Configurações faz a nova página entrar subindo; voltar nessa ordem faz entrar descendo. Transição de 320 ms com curva suave e opacidade. A troca não espera a animação terminar para carregar os dados. Preferência de movimento reduzido do sistema respeitada.

Dolphin: a busca agora distingue títulos de jogos e emuladores reconhecidos pelo nome ou executável. A consulta do Dolphin prioriza a página do emulador e exige contexto compatível. O namespace de cache mudou para impedir reaproveitamento do jogo homônimo. O logo real foi validado em https://en.wikipedia.org/wiki/Dolphin_(emulator). Imagens do domínio thumb.wikimedia.org também são aceitas; o placeholder fica oculto atrás de imagens transparentes carregadas. Nomes e caminhos configurados não são alterados automaticamente.

## Configurações recomendadas para as próximas rodadas

1. Uso diário: iniciar minimizado e escolher se Fechar mantém o agente na bandeja ou encerra o aplicativo. Manter explicação clara de como isso afeta a sincronização automática.
2. Notificações: conflitos e erros habilitados, sucesso de sincronização opcional, opção de silêncio temporário.
3. Aparência e acessibilidade: escala da interface (100%, 110%, 125%) e preferência de animações (seguir Windows, completas ou reduzidas). O seguimento da opção do Windows já funciona nesta entrega.
4. Sincronização: pausa global por 15 minutos, 1 hora ou até reativar, com estado e retomada visíveis; o controle por jogo já existe.
5. Backups: limites por quantidade, idade e espaço, mostrando o impacto antes de aplicar limpeza e preservando a revisão recente e a cópia de recuperação. Retenção exige implementação real no motor; nenhum seletor de retenção sem efeito foi adicionado.
6. Informações dos jogos: permitir buscas online, escolher a correspondência correta, substituir uma imagem e atualizar somente o cache daquele jogo. Isso cobre nomes ambíguos sem associar imagens por aproximação.
7. Diagnóstico: estado do WebView2, rclone, destino e API, além de exportação local de diagnóstico para facilitar suporte.

Sugestão de prioridade: primeiro notificações, iniciar minimizado e pausa; depois retenção e correspondência manual de capas. Estas são propostas, não novos controles entregues nesta rodada.

## Validação

84 verificações passaram: 24 no WebView2 real, 23 no navegador em quatro larguras, 15 de inicialização e controles da janela, 13 de sync/restore e 9 de API/CLI/configuração. As operações usaram cópias isoladas; a configuração original foi comparada byte a byte após os testes. Sem erros JavaScript.

Testes novos verificam larguras intermediárias da sidebar e deslocamentos intermediários das páginas, imagem real em registros do histórico, rejeição de cache incorreto do Dolphin, logo/descrição corretos, movimento reduzido e atributo nativo dos cantos. As capas de FIFA 14 e Lego Batman continuam carregando.

Build release dos dois executáveis e frontend concluído. Lint sem erros; permanece um aviso anterior sobre a dependência accent no App.jsx. A ferramenta Computer Use de captura nativa falhou por timeout, inclusive após repetir e reiniciar. Por isso o arredondamento foi validado pelo atributo DWM, não por inspeção de pixels da moldura. Conteúdo e interações foram verificados no WebView2 real.

Evidências: native-results.json, browser-results.json, historico-com-imagens.png, dolphin-correto.png e arquivos de viewport nesta pasta; outputs/startup-window-2026-11-06/test-results.json; app/tests/test-1793990396601/result.json; C:\Users\Luccas\Documents\savesync\app\tests\api-1793990740137/result.json.

## Arquivos

app/src/webui.cpp, gameinfo.cpp/h e api.c; app/ui/src/App.jsx/CSS; components/Sidebar.jsx/CSS, Views.jsx/CSS, GameArtwork.jsx e GameCard.css. Teste novo: app/tests/test-motion-history.cjs. Consulta nativa de teste: work/check-native-corners.ps1 na área desta conversa. Originais preservados em work/motion-history-2026-11-06/originals.

Pacote sem saves ou configuração pessoal. Extraia tudo e execute savesync.exe ou Abrir SaveSync.bat. O fechamento da janela continua mantendo o agente na bandeja, conforme a preferência atual do app.
