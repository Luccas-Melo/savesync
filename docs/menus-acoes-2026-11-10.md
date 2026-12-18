# Menus e ações dos jogos — 10/11/2026

- Menu de contexto nos cards: detalhes, sincronização, pausa/ativação automática e remoção. Posicionamento limitado à janela, hover e navegação por teclado.
- Remoção em botão de largura total com ícone de lixeira e detalhes vermelhos. Confirmação modal compartilhada com foco inicial em Manter jogo. Remove somente o cadastro; saves e backups permanecem intactos.
- Descrição limitada a três linhas, com Mostrar mais/Mostrar menos na biblioteca e nuvem.
- Status dos jogos na bandeja abre a biblioteca e o progresso do agente, sem a mensagem antiga de config.json. Comunicação enviada pela thread da interface; pedido pendente preservado na abertura inicial.

## Validação

Build Windows GUI/CLI e frontend concluídos. 15 verificações de interface com dados isolados passaram, incluindo regressões de mídia, seleção em lote e sanfonas. O evento da bandeja foi simulado no teste da interface; o clique na bandeja do Windows não foi automatizado nesta rodada. Nenhum save real foi alterado.
