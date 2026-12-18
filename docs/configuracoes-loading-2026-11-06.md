# SaveSync — identidade da bandeja, loading 3D e configurações — 06/11/2026

## Bandeja

O menu anterior usava Segoe UI e glifos Segoe MDL2 Assets. Agora usa a mesma fonte do frontend (Satoshi) e desenhos vetoriais derivados das coordenadas de Icon.jsx, com antialiasing e traços de 1,9 px. As superfícies e estados seguem os tokens do menu customizado do aplicativo, incluindo o tema claro e o alto contraste. Mantidos os seis comandos originais, IDs, foco e seleção nativos do Windows.

Os WOFF2 existentes tinham nomes internos de família não utilizáveis pelo seletor GDI. Foram gerados TTFs privados com nomes de família/estilo corrigidos, preservando os contornos originais. O teste GetTextFace confirmou Satoshi, sem fallback para Segoe UI. AddFontResourceExW com FR_PRIVATE não instala fontes no Windows: a fonte é disponibilizada somente ao processo enquanto o menu está aberto. Referência: https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-addfontresourceexw

As imagens tray-dark.bmp e tray-light.bmp foram renderizadas pelas rotinas reais de desenho/medição com a fonte privada. São prévias da área desenhada pelo app, não uma captura externa do popup do Windows. O contorno externo e o descarte do popup continuam geridos pelo Windows.

## Loading

Logo com rotação de 360 graus no eixo X a cada 4,2 segundos, com pausa entre voltas. O spinner fica abaixo da logo, com rotação independente e centro estável. A logo permanece centralizada; não há skeleton de cards misturado à abertura.

A etapa anterior ao WebView2 também tem projeção da rotação da logo e spinner nativo, desenhados por um timer encerrado quando o controlador fica pronto. HTML inicial e React usam a animação CSS com perspectiva. A abertura não espera o fim da animação nem insere atraso artificial. As opções de movimento do SaveSync são persistidas e consideradas pelo splash nativo.

## Configurações entregues

- Aparência: escala nativa de 100%, 110% e 125%, além de Completas, Reduzidas ou Seguir Windows para animações. O zoom usa o controlador WebView2, permitindo que a interface responda ao espaço disponível.
- Inicialização: iniciar minimizado na bandeja. Abrir janela continua disponível; o parâmetro explícito --web também abre a janela. A opção Iniciar com o Windows existente continua separada.
- Fechamento: manter o agente na bandeja (padrão) ou encerrar o aplicativo ao fechar a janela. Ambos os comportamentos foram testados.
- Notificações da bandeja: erros/conflitos habilitados por padrão; sincronizações concluídas opcionais, desabilitadas por padrão. Mensagens de resultado dentro da janela continuam visíveis.
- Pausa: 15 minutos, 1 hora ou até retomar, com estado visível e botão de retomada. Afeta somente tarefas automáticas e eventos de processo; ações manuais continuam disponíveis. Operações já iniciadas terminam com segurança, e os próximos jogos da fila não começam enquanto a pausa estiver ativa. O prazo é verificado pelo agente, mesmo sem a janela aberta.
- Histórico: quantidade de revisões anteriores por jogo (1 a 32), idade máxima em dias e limite de dados por jogo em MiB. Zero desativa os critérios de idade/dados. O padrão anterior de dez revisões foi preservado.
- Informações dos jogos: permitir ou impedir novas buscas de capas/descrições online. Desativar remove imagens externas da biblioteca e bloqueia os dois endpoints de metadados; imagens locais continuam disponíveis. Isso não desliga a sincronização dos saves. A página do jogo oferece Atualizar informações para consultar novamente a fonte.

Retenção: aplicada ao publicar novos backups. O limite em MiB considera o tamanho dos saves antes da compressão, não o tamanho físico do ZIP. O save atual e as cópias locais de recuperação não são apagados. Ao menos uma revisão anterior é mantida, mesmo que exceda idade/tamanho. O índice do histórico é gravado antes da remoção de arquivos antigos, impedindo que uma falha de atualização do índice deixe referências para arquivos apagados. A capacidade interna foi ampliada para comportar a nova entrada antes da poda ao limite escolhido.

Preferências do agente ficam em preferences.json no diretório local do SaveSync, com escrita atômica e validação de tipos, intervalos e opções. Elas são independentes do config.json dos jogos. Escala e aparência da janela permanecem no perfil da interface; o tema da bandeja é mantido em interface.json. Nenhuma preferência pessoal ou chave de inicialização do Windows foi alterada nos testes.

Não foram adicionados nesta rodada um seletor manual de imagens nem importação de correspondências de jogos; o controle de informações entregue é de busca online e atualização da fonte existente.

## Validação

90 verificações aprovadas: 30 de interface no WebView2 real, 16 de logo/inicialização/janela, 18 de API/preferências, 13 de sync/restore e 13 de migração. Sem erros JavaScript. Lint sem erros; permanece o aviso anterior de dependência accent no App.jsx.

Testados controles reais, persistência, escala de 125% sem overflow horizontal, encerramento do agente pela janela, início minimizado, pausa que impede upload automático e retomada que reativa o envio, busca online desativada, limites por quantidade/idade/dados, Unicode, ZIP corrompido e restore. A rotação CSS foi amostrada em quatro instantes para confirmar pausa e matriz de rotação X; o spinner foi amostrado independentemente para confirmar giro sem deslocamento.

Medição desta rodada: biblioteca visível em aproximadamente 4.0 segundos com perfil novo e 2.9 segundos na reabertura. Resultado dependente do runtime/máquina; a biblioteca não espera a leitura do destino lento.

Testes usam pastas isoladas e cópias limitadas de saves. A configuração original foi comparada byte a byte ao final. O provedor rclone de migração é controlado e não acessa nuvem real. Nenhum save pessoal foi sincronizado, restaurado ou podado pelo desenvolvimento.

## Arquivos e evidências

Novos: app/src/preferences.c/h, tray_icons.cpp e app/ui/src/PreferencesContext.js. Alterados: main.c, app.h, webui.cpp, gameinfo.cpp, api.c, sync.c, guard.c, v2.c/h, tray_menu.c/h, build.bat, App.jsx/CSS, Views.jsx, GameArtwork.jsx, GameProfileInfo.jsx, useGameInfo.js e index.html. Fontes TTF em app/ui/public/fonts.

Novos testes: test-preferences-api.cjs, test-preferences-brand.cjs e test-logo-startup.cjs. Evidências: native-results.json, startup/test-results.json, configurações-*.png, tray-dark.bmp, tray-light.bmp e C:\Users\Luccas\Documents\savesync\app\tests\preferences-api-1793996184047/result.json. Core: app/tests/test-1793995902217/result.json. Migração: outputs/storage-tray-2026-11-06/migration-results.json. Originais em work/preferences-brand-2026-11-06/originals na área desta conversa. O gerador da fonte está em work/prepare-native-satoshi.py; FontTools/Brotli são ferramentas de desenvolvimento, não dependências do executável.

## Executar

Encerre a versão antiga por Sair na bandeja, extraia o ZIP inteiro e abra savesync.exe ou Abrir SaveSync.bat. Não copie só o EXE: a pasta webui inclui as fontes usadas pela bandeja. O pacote não contém saves, tokens, configurações pessoais ou provedores de teste. A organização SaveSync_Data/Saves da rodada anterior foi preservada; clientes anteriores à mudança de estrutura continuam precisando de atualização para esse layout.
