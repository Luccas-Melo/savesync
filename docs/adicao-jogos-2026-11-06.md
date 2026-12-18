# SaveSync — cadastro e adição rápida — 06/11/2026

Implementação aplicada no projeto local C:/Users/Luccas/Documents/savesync. A identidade visual, a biblioteca com artworks, o drawer de detalhes, a barra de título e os temas existentes foram preservados.

## Como usar

- **Adicionar**: digite qualquer nome ou escolha uma sugestão. Informe uma pasta de saves existente e, se desejar, o executável. A sincronização automática começa desmarcada; marque-a apenas se quiser ativá-la para esse jogo.
- **Adição rápida**: escolha sugestões detectadas, consulte os jogos cadastrados para editá-los, ou crie entradas com Novo jogo. Inclua vários jogos e use Salvar seleção. Remover da fila descarta somente a edição pendente; não exclui o jogo da biblioteca.
- Campos e preferências podem ser revisados antes de salvar. As falhas ficam no início de cada item; os itens já salvos saem da fila. O cadastro não sincroniza, move nem sobrescreve os saves.
- Para editar um cadastro, abra Adição rápida → Cadastrados → selecione o jogo. O ID é mantido, preservando a associação com seu histórico.

## Correções e componentes

- GameSuggestionAutocomplete: referência inexistente eliminada; nome livre controlado; consulta do catálogo sem varrer o disco em cada tecla; seleção por teclado; cancelamento de respostas antigas e sem reabrir o menu após escolher.
- GameManagerDialog.jsx/CSS: formulário manual e fila de adição/edição, seleção de detectados/cadastrados, inclusão em lote, remoção da fila, erros por item, foco e Escape, rolagem independente em janela larga e disposição vertical em janela estreita.
- App.jsx: integração dos fluxos, proteção contra operações simultâneas, atualização da biblioteca e timeline após salvar, feedback de resultados parciais.
- TopBar.jsx: acesso à adição rápida mantendo a estrutura existente.
- lib.js: timeout opcional para seletores nativos e eventos de cadastro/edição no histórico de atividades.
- api.c: add interpreta booleanos e valores numéricos legados; valida pasta/nome, normaliza executável para o nome do processo, identifica duplicidades e só publica alterações na memória após persistir. Novo update-game preserva o ID. Novo suggest consulta o catálogo. detect aceita includeExisting e comunica catálogo ausente/inválido.
- manifest.c/h: busca por título e preferência por pasta de save existente; tamanho mínimo correto do cabeçalho v3; correção do comprimento ao remover glob final.
- webui.cpp/h: seletor Windows com memória válida, inicialização COM e proprietário; cancelamento tem resposta própria. A espera pelo usuário não segura o bloqueio de sincronização.
- build.bat: compilação explícita UTF-8 para os textos em português.
- app/tests/test-add-games.cjs: testes de API, persistência e interface com configuração isolada.

Arquivos alterados/criados: app/src/api.c; app/src/manifest.c; app/src/manifest.h; app/src/webui.cpp; app/src/webui.h; app/ui/src/App.jsx; app/ui/src/lib.js; app/ui/src/components/TopBar.jsx; app/ui/src/components/GameSuggestionAutocomplete.jsx; app/ui/src/components/GameManagerDialog.jsx; app/ui/src/components/GameManagerDialog.css; app/build.bat; app/tests/test-add-games.cjs; este relatório em docs/adicao-jogos-2026-11-06.md.

Uma cópia dos arquivos anteriores à alteração está em work/add-games-2026-11-06/originals, na área de trabalho desta conversa.

## Validação realizada

- Build release de savesync.exe e savesync-cli.exe com React, WebView2Loader.dll e manifest.bin.
- 13 regressões de sincronização/restore: Unicode, revisão redundante, mudança de conteúdo com timestamp preservado, histórico, restauração exata com cópia de recuperação, sincronização após restore, propagação entre dispositivos, exclusão, destino inválido, head inválido e ZIP corrompido.
- 9 regressões de API/CLI: token, list/history, restore, preferências, configuração, probe, erro com rclone ausente e exit code de erro da CLI.
- 18 verificações novas: nome livre, auto=false, executável completo, duplicidade, entradas inválidas, Unicode, catálogo, detecção sem mutação, edição mantendo histórico, falha de persistência com rollback, reinício do processo, seletor sem janela, cadastro renderizado, autocomplete por teclado, fila de edição, falha parcial, resoluções e foco.
- Revisão renderizada em 1920×1080, 1600×900, 1366×768 e 700×620, sem overflow horizontal no diálogo/página.
- 3 verificações no executável com WebView2 real: frontend carregado; cadastro pela ponte nativa com persistência e atualização da biblioteca; abertura da fila de edição. Nenhum erro JavaScript capturado nas duas modalidades de revisão.
- Dados de teste separados e sincronização apenas para destinos de teste. Nenhum save ou configuração real do usuário foi alterado pelos testes.

Evidências: test-results.json, native-results.json e capturas nesta pasta de resultados. As capturas usam cadastros de teste isolados; não representam a biblioteca real do usuário.

## Limitações e diferenças restantes para o EmuSync

A comparação foi orientada por [Quick add/update](https://github.com/emu-sync/EmuSync/wiki/Quick-add-games-section), [cadastro de jogos](https://github.com/emu-sync/EmuSync/wiki/Setting-up-a-game-sync), docs/analise-emusync.md e os fontes de interface extraídos em _analysis/sources/renderer/renderer/views/game. REA é a ferramenta de análise usada no histórico; não é uma dependência de execução do SaveSync.

| Recurso | Estado após esta rodada |
| --- | --- |
| Nome livre e sugestão de catálogo | Implementados |
| Adição/edição de vários jogos em uma fila | Implementada |
| Preferência automática e executável por jogo | Implementados |
| Alteração do caminho neste PC preservando histórico | Implementada; não migra os arquivos do caminho anterior |
| Seleção de vários caminhos candidatos por jogo | Ainda não implementada; o detector escolhe a primeira pasta compatível, priorizando saves |
| Mapeamentos de pastas de outros dispositivos | Ainda não implementados na interface |
| Limite configurável e gerenciador de backups locais | Ainda não implementados; a opção sem efeito foi removida do formulário. Histórico remoto e cópias de recuperação existentes foram preservados |
| Login direto em provedores/OAuth | Fora desta rodada; transporte por pasta ou rclone configurado continua existente |
| Excluir jogo da biblioteca / importar biblioteca de outra máquina | Fora desta rodada |

O detector usa os placeholders suportados pelo manifesto local e retorna no máximo 128 sugestões; não é um scanner completo de lojas, emuladores ou todos os padrões Ludusavi. A busca do catálogo devolve até 12 sugestões por consulta. Pastas não detectadas podem ser cadastradas manualmente.

Os seletores de pasta/executável foram corrigidos e compilados, mas a seleção e o cancelamento dentro dos diálogos nativos não puderam ser validados automaticamente: o helper de controle de janelas retornou timeout. O caminho digitado e o cadastro nativo foram validados. O lint termina sem erros, mantendo avisos anteriores em TitleBar.jsx e App.jsx.

A lógica de sincronização e restauração não foi alterada nesta rodada. rclone, configuração, histórico remoto, API/CLI e cópias de recuperação mantêm o funcionamento anterior.
