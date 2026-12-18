# SaveSync — perfis pessoais de ports — 09/11/2026

## Como usar
Em Configurações > Perfis pessoais de ports, informe um nome, escolha o executável .exe do port e a pasta existente que contém apenas seus saves. Salve o perfil e abra Adição rápida. Confira o candidato e a pasta antes de adicionar o jogo à biblioteca. Criar uma regra não adiciona o jogo nem inicia uma sincronização.

Podem ser guardados até 16 perfis. O executável não é executado: seu conteúdo é identificado por SHA-256 para evitar que outro jogo com o mesmo nome de arquivo seja confundido com ele. Depois de atualizar o executável, edite e salve novamente a regra. O limite de leitura é de 512 MiB por executável e a busca reaproveita a leitura quando vários perfis usam o mesmo arquivo na mesma pasta.

Quando os saves ficam abaixo da pasta do executável, o caminho é guardado como relativo. Ao mover a instalação inteira, use Analisar pasta de jogo ou adicione a nova localização às pastas de busca. Para atualizar a localização lembrada pelo perfil, edite e escolha o executável no novo endereço. Saves externos ficam com caminho fixo; não são tratados como uma subpasta da instalação. Se o executável fica numa subpasta bin e os saves ficam fora dela, a regra também usa caminho fixo: revise ao mover a instalação.

A busca normal inclui a pasta lembrada por cada perfil, além dos locais e limites existentes. A análise de uma pasta explícita continua concentrada apenas no local escolhido. Saves que desapareceram são mostrados como Precisam configurar, com caminho de save vazio, sem sugerir a instalação inteira. Os perfis incluídos de SpartanPort, Zelda64Recomp, Ship of Harkinian e Nebula continuam funcionando.

Editar uma regra altera futuras sugestões, não o jogo já cadastrado. Ajuste o cadastro existente pela Adição rápida quando necessário. A remoção exige confirmação e mantém jogos, saves e backups, inclusive quando a instalação do perfil já não está disponível.

## Segurança e armazenamento
As regras ficam em %LOCALAPPDATA%/SaveSync/port-profiles.json, separadas de config.json, da nuvem e das pastas de busca. Listar e alterar exige a credencial local da API. Gravações usam arquivo temporário com permissões do usuário/SYSTEM e substituição atômica; arquivos inválidos e falhas de gravação preservam as regras anteriores. Arquivo ilegível gera aviso, mantendo a detecção dos perfis incluídos.

São recusados caminhos relativos de entrada, raízes de unidades, executáveis ausentes ou diferentes de .exe, links/reparse points nos caminhos, saves na própria pasta do executável ou em seus ancestrais e perfis duplicados por nome/ID. Uma pasta de saves abaixo da instalação é aceita; a instalação inteira não é inferida como save. O fingerprint identifica o arquivo selecionado, não certifica a origem, segurança ou compatibilidade do port e de seu formato de save.

## Validação
A bateria dedicada está em app/tests/test-personal-ports.cjs, com dados isolados e seletores nativos simulados na interface. Cobre autenticação, persistência e reinício, busca padrão/explicitada, cópia da instalação, executável diferente do mesmo tamanho/nome, atualização da regra, save ausente, save externo, entradas inválidas, links, versão/arquivo corrompido, falha de gravação, limite de 16, remoção offline e fluxo real de criação/edição/adição/remoção. Capturas em 1366 e 700 px verificam ausência de overflow.

O executor app/tests/run-security-checks.cjs foi ampliado para incluir perfis pessoais e regressões de detecção. As opções --with-drive e --audit incluem Google Drive simulado e consulta dos avisos conhecidos do frontend. Nenhum teste usa saves pessoais ou a autorização Google real. Esta bateria não substitui auditoria externa nem garante ausência de vulnerabilidades.

## Pacote
Encerre a versão antiga por Sair na bandeja, extraia todo o ZIP e abra Abrir SaveSync.bat. As regras e configurações ficam no perfil Windows e não são incluídas na distribuição. WebUI, manifestos e loader do WebView2 devem permanecer junto dos executáveis. O rclone continua opcional e não está incluído.

Resultado final: 15 grupos dedicados aos perfis pessoais aprovados; bateria integrada com interface, segurança, detecção, API, conflitos, restauração e recuperação offline aprovada. Passaram os 34 grupos simulados do Google Drive e as seis regressões visuais de biblioteca, conexão e progresso. Build Windows x64/frontend e lint concluídos; npm audit sem avisos conhecidos nesta execução.
