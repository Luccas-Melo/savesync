# SaveSync — bandeja e ports — 06/11/2026

O menu da bandeja agora usa uma janela própria sem moldura: 220 × 232 pixels lógicos, cantos recortados de verdade, seis ações compactas, ícones vetoriais Satoshi e hover com transição. Preserva cores, tema e preferência de movimento. Permite setas, Home/End, Enter, Escape e controles nomeados para acessibilidade. As ações originais permanecem ligadas ao agente.

A detecção passa a consultar também portable-games.json, um registro extensível de perfis. Perfis iniciais: God of War III / SpartanPort e Majora's Mask / Zelda64Recomp. Não é uma detecção universal de todo port ou recompilação.

No SpartanPort real em C:\Users\Luccas\Documents\gow3-windows, foram confirmados somente por leitura: bin\spartanport-probe.exe e user\savedata\1\CUSA01623. O launcher não é usado para monitorar o jogo. A pasta user inteira não é adicionada, pois contém caches e outros dados. Aceita user_dir personalizado, aliases antigos, contas numéricas e regiões CUSA01623/CUSA01715.

A adição rápida exibe origem e tipo e oferece “Analisar pasta de jogo”. O usuário escolhe a instalação e revisa o candidato antes de cadastrar. Pastas sem um perfil ou sem saves confirmados continuam disponíveis para cadastro manual. A CLI oferece --detect-json [pasta] sem cadastrar ou sincronizar.

Validação: popup real isolado com 15 verificações de tamanho, região dos cantos, ausência de moldura, pixels de hover, teclado, clique e fechamento. Imagens: menu-real-idle.bmp e menu-real-hover.bmp na pasta de evidências. A ferramenta de inspeção do desktop não respondeu; a validação nativa abriu a própria implementação do popup e enviou mensagens somente para essa janela de teste.

Detecção: dez verificações passaram, incluindo a instalação real e a busca automática, diretórios customizados absolutos/relativos, Unicode, alias antigo, múltiplas contas/regiões, ausência de saves, título desconhecido, Zelda e preservação da configuração isolada. Não houve sincronização, restore ou alteração de saves pessoais.

Build Windows release com frontend React e WebView2 concluído. O pacote deve manter portable-games.json, manifest.bin, WebView2Loader.dll e webui/ junto aos executáveis.

Referências primárias: https://github.com/FelipePrado0/SpartanPort e https://github.com/Zelda64Recomp/Zelda64Recomp .
