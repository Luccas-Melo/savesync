# SaveSync — janela, loading em Y e ports — 06/11/2026

## Alterações

A logo atual gira no eixo Y nas três etapas de abertura: tela nativa, HTML inicial e React. A rotação começa no primeiro ciclo, sem esperar vários segundos parada. O desenho nativo é composto em memória antes de aparecer para evitar cintilação; usa a mesma brand-mark.png do frontend, com indicador de progresso independente. O WebView permanece oculto até a navegação inicial estar pronta. As preferências de movimento reduzido continuam respeitadas.

O WebView preenchia todo o cliente e interceptava os pontos de redimensionamento. O host agora mantém oito áreas nativas sobre suas bordas, encaminhando o arraste para o redimensionamento padrão do Windows. Elas desaparecem ao maximizar e voltam ao restaurar. A barra personalizada e a área do frontend continuam encostadas na borda, sem adicionar moldura cinza ou margem. O tamanho mínimo acompanha o DPI.

O menu da bandeja conserva o visual aprovado. Tanto o popup quanto seus controles restauram explicitamente o cursor de seta ao receber o mouse, eliminando o cursor de carregamento herdado.

A detecção passa a incluir Super Mario Galaxy/Nebula e Ocarina of Time/Ship of Harkinian, além dos perfis anteriores. A instalação versionada do Nebula é resolvida usando current.json; a detecção usa NebulaRuntime.exe e a pasta dedicada %LOCALAPPDATA%/Nebula/saves. Cada instalação do Ship usa soh.exe e sua pasta Save, com nomes distintos para permitir adicionar as variantes separadamente. Os perfis ficam em portable-games.json; não se trata de detecção universal de todo port.

## Instalações reais verificadas somente por leitura

- Mario Galaxy: D:/Games/Super Mario Galaxy; saves em C:/Users/Luccas/AppData/Local/Nebula/saves.
- Zelda: D:/Games/Zelda Ocarina of Time/Save.
- Zelda Cell: D:/Games/Zelda Ocarina of Time Cell/Save.
- SpartanPort permanece detectado no caminho confirmado anteriormente.

Nenhum save pessoal foi sincronizado, restaurado ou alterado. Testes de escrita utilizaram pastas isoladas; a configuração pessoal foi comparada antes/depois.

## Verificação

- 38 verificações nativas de bordas, roteamento do arraste ao Windows, cursores, maximizar/restaurar e formato da logo em Y.
- 17 verificações do popup real, incluindo cursor antes ocupado, hover, região arredondada, teclado e clique.
- 16 verificações de loading/interface/abertura no executável WebView2: sem skeletons de jogos durante a abertura, animação em Y, spinner independente, barra, maximizar/restaurar, fechar e reabrir.
- Janela real: oito áreas de borda acima do WebView e redimensionamento sincronizado entre Windows e frontend, sem faixa de moldura.
- Testes de detecção com diretórios próprios, variantes do Ship, Nebula e instalação versionada, incluindo rejeição de travessia de diretório.

A validação de bordas cobre o encaminhamento das mensagens de arraste ao Windows e o redimensionamento real por API na janela WebView. Não foi realizado um gesto físico de arraste com o mouse do desktop.

## Google Drive sem Auth0

É possível integrar diretamente por OAuth 2.0 do Google, sem serviço de autenticação intermediário ou servidor próprio. O uso padrão da API do Drive não tem custo adicional dentro das cotas; os arquivos consomem o armazenamento da conta. Não há garantia de gratuidade ilimitada ou de política futura.

A integração OAuth direta ainda não foi implementada neste pacote. A implementação proposta usa credencial do tipo Desktop, navegador padrão, retorno local, state e PKCE, tokens protegidos pelo Windows e permissão drive.file para os arquivos criados pelo SaveSync. É necessário configurar o projeto/consentimento/credencial OAuth no Google e validar a conexão real. Aplicativos em Testing têm expiração de autorização em sete dias para esses escopos. Para distribuição, devem ser atendidos os requisitos de publicação do Google.

Seu computador já possui G:/Meu Drive montado; o transporte por pasta existente pode usar uma pasta dentro desse destino, sem implementar OAuth próprio. Isso depende do cliente do Drive para enviar os arquivos e não equivale a uma conexão direta da API.

Fontes primárias:
- https://developers.google.com/workspace/drive/api/guides/limits
- https://developers.google.com/identity/protocols/oauth2/native-app
- https://developers.google.com/workspace/drive/api/guides/api-specific-auth
- https://developers.google.com/identity/protocols/oauth2
- https://github.com/keepvaibin/nebula (também conferido no código e README locais instalados)
- https://github.com/HarbourMasters/Shipwright
