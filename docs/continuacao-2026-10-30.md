# Continuação do SaveSync — 30/10/2026

O ponto de partida local tinha o frontend React com identidade verde/ciano, artwork Steam e autostart já implementados, além de exe/CLI e testes manuais em _work. O README anterior descrevia um estado mais antigo. O histórico completo do OpenCode não estava acessível; não foi possível confirmar seu último comando.

Correções desta continuação:
- Build reconstrói React antes dos executáveis e verifica cópias essenciais.
- Conversões Unicode e referência do controller corrigidas no host WebView2; validação de index/runtime antes da abertura e fallback nativo com --window.
- Restore compartilhado entre CLI e API, preparado em staging e com preservação da pasta anterior; ação de restore disponível nos detalhes do jogo.
- Hashes e revisões v2 usados também no status, detecção de exclusões e alterações sem mudança de timestamp.
- Extração Unicode, erros de escrita/ZIP e proteção de arquivos locais contra restore inválido.
- Publicação recusada se head estiver ilegível ou se a revisão anterior não puder ser arquivada. Falhas de manifesto/head não confirmam a revisão local.
- API/CLI comunicam falhas reais; configuração editável, teste do destino e escrita por substituição do arquivo de configuração.
- Operações de API e sync serializadas entre processos; o timer automático pula jogos reconhecidos como em execução.
- Autostart grava o caminho com aspas; datas de histórico legíveis e precisão de timestamps corrigida.
- Transporte rclone reconhece os códigos de ausência 3 e 4, conforme https://rclone.org/docs/#exit-code.

Validação: ver os testes app/tests/test-savesync.cjs e app/tests/test-api.cjs e o relatório entregue na conversa. Ambos usam SAVESYNC_DATA_DIR para dados isolados. Execute o segundo com o agente real fechado: ele se recusa a testar se o pipe já estiver ocupado. Os testes criam suas próprias pastas e não apagam os saves reais.

Uso do pacote: extraia tudo e abra Abrir SaveSync.bat para a janela React. savesync.exe sem argumentos mantém o comportamento anterior de agente na bandeja; duplo clique no ícone abre a interface. --web abre React; --window abre a janela nativa. O runtime WebView2 deve existir na máquina. O pacote inclui loader, frontend e manifesto, não instala o runtime e não inclui rclone.

Recuperação: antes de substituir a pasta de saves, a pasta anterior é renomeada para <pasta>.savesync-backup-<pid>-<contador>, no mesmo diretório pai. Essas cópias são preservadas, sem limpeza automática. Falhas de staging também podem deixar uma pasta .savesync-stage-* para inspeção. Não configure a pasta de nuvem dentro da pasta de saves.

Limitações ainda abertas:
- A publicação remota consiste em vários arquivos; não é uma transação com compare-and-swap entre dispositivos. Uma interrupção entre payload, manifesto e head requer recuperação pelo histórico. Não executar escritores simultâneos em PCs diferentes.
- A interface despacha operações no thread WebView2 e pode pausar durante I/O lento. Teste com nuvem real e validação visual completa continuam pendentes.
- As cópias locais preservadas consomem espaço e exigem limpeza manual após conferência.
- O manifesto tem limite de 4096 arquivos e caminho relativo UTF-8 de 255 bytes: a operação falha em vez de confirmar uma leitura parcial acima desses limites.
- OAuth permanece sob responsabilidade do rclone; scanner de stores, deduplicação de histórico e instalador não foram implementados nesta continuação.
