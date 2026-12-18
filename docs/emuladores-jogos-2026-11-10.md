# SaveSync — emuladores e jogos no disco D:
Atualizado em 10/11/2026.

A busca automática prioriza pastas de emuladores nos discos locais e reserva sua primeira camada antes de percorrer pastas genéricas grandes. Respeita profundidade, limites de varredura e exclusão de links e discos virtuais do Google Drive.

Reconhece saves individuais: RPCS3 pelo PARAM.SFO de cada save; Dolphin/Wii pelo banner; Cemu pelo meta.xml e pasta user de cada jogo; Ryujinx pelo identificador de aplicação do contêiner; Yuzu/Eden/Citron/Sudachi/Suyu por jogo e perfil. Nomes de ROMs de Switch com identificador ajudam a recuperar o título sem abrir seu conteúdo ou ler chaves. Sem título confiável, o identificador é exibido. Perfis e contêineres diferentes recebem nomes distintos.

No PS2, os cartões podem reunir vários jogos. O cartão completo continua disponível como unidade de backup. Sugestões individuais de ROMs são marcadas como cartão compartilhado e exigem escolha explícita; não isolam um jogo do cartão. Citra e Lichii/Fritchii aparecem como instalações que podem precisar da pasta de saves.

A detecção apenas consulta metadados e caminhos. Não cadastra automaticamente, não executa emuladores e não modifica saves. Use Adição rápida para revisar e incluir resultados. Jogos sem saves criados ou fora dos caminhos conhecidos podem precisar de seleção manual.

Validação final neste computador: 8 candidatos de emuladores, 35 entradas de saves emulados e 2 jogos de PS2 com cartão compartilhado. 437 pastas, sem atingir o limite. Nomes únicos por perfil confirmados. Fixtures cobrem PS3, Wii, Cemu, Ryujinx, offsets inválidos, links, cartões e preservação de arquivos. Configuração de teste separada; nenhuma sincronização com dados pessoais.

O frontend desta entrega preserva os arquivos de produção da versão anterior. A correção está no detector nativo e no catálogo.

Referência do formato de banner: https://github.com/dolphin-emu/dolphin/blob/master/Source/Core/DiscIO/WiiSaveBanner.h
