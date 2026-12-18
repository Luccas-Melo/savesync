# SaveSync — pastas de busca e detecção orientada — 09/11/2026

## Entrega
Configurações > Detecção de jogos permite adicionar até 12 pastas de busca para ports e recompilações e definir de 1 a 4 níveis de profundidade, com padrão de 2. As pastas complementam os locais padrão existentes; não são destinos de backup. Remover da lista não apaga pastas, saves ou cadastros. A busca continua manual, ao usar Adição rápida ou Analisar pasta de jogo, e não bloqueia a abertura do aplicativo.

A configuração é persistida em %LOCALAPPDATA%/SaveSync/detection-settings.json, separada de config.json. Adição/remoção são operações incrementais autenticadas, com validação de caminhos completos, duplicatas, limite de raízes, profundidade e rejeição de raízes de unidades ou links como pasta selecionada. Remover uma pasta que ficou indisponível continua permitido. A gravação usa arquivo temporário e substituição posterior; erros preservam a configuração anterior. Um arquivo ilegível não é sobrescrito por padrões silenciosamente.

Adição rápida distingue Pronto para adicionar, Precisa configurar os saves e Já cadastrado, com contagem e filtro pelo select do design system. Incluir prontos inclui somente novos candidatos com pasta de saves confirmada, dentro do filtro atual; não configura automaticamente jogos já cadastrados ou incompletos.

Um perfil conhecido cujo executável foi encontrado, mas cuja pasta de saves não foi localizada, passa a aparecer com instalação reconhecida e campo de saves vazio. A instalação nunca é preenchida automaticamente como save. O usuário precisa escolher uma pasta existente antes de salvar. Jogos já cadastrados são identificados pelo ID/caminho e, quando o candidato não tem pasta, pela correspondência única de nome e executável. Isso permite reconhecer um port configurado manualmente sem trocar a pasta escolhida pelo usuário.

A análise informa quantas pastas de ports foram visitadas, profundidade, limites atingidos, raízes adicionais indisponíveis e problemas de configuração ou perfis. A busca de ports mantém limite de 768 pastas e a lista de detecção, de 128 candidatos. Analisar uma pasta explícita concentra a busca nesse local e ignora as demais raízes durante essa análise.

A CLI existente continua listando apenas sugestões com saves confirmados por padrão. A API detect aceita includeIncomplete:true para o novo fluxo. A busca explícita e o cadastro manual continuam disponíveis. Os perfis anteriores de SpartanPort, Zelda64Recomp, Ship of Harkinian e Nebula foram preservados; esta rodada amplia o alcance e o diagnóstico, sem inventar suporte a executáveis desconhecidos.

## Validação
- Build Windows x64 e Vite concluídos; lint sem erros ou avisos.
- 15 grupos de testes novos com dados isolados: autenticação, padrões, persistência após reinício, destino separado, entradas inválidas, limite de 12 raízes, incompletos sem pasta inventada, profundidade, análise explícita, teto de 768 pastas, configuração ilegível, erro de gravação, remoção de raiz indisponível, interface, inclusão seletiva, cadastro completo e identificação posterior do port manualmente configurado.
- 12 regressões de detecção de ports e 19 de cadastro/edição passaram, incluindo várias contas/regiões, Unicode, instalações versionadas, análise SpartanPort, teclado e responsividade.
- 9 verificações da API e 16 de restauração e recuperação passaram no executável atualizado.
- Capturas conferidas em 1366 e 700 px. O teste anterior de cadastro também cobre quatro resoluções.
- Teste mantido em app/tests/test-detection-settings.cjs; SAVESYNC_TEST_WORKSPACE define o diretório das evidências e SAVESYNC_PLAYWRIGHT_MODULE habilita a validação de interface. Os seletores nativos foram simulados no teste de interface, sem abrir janelas no computador do usuário.

Nenhum save pessoal foi substituído, movido ou sincronizado pelos testes. A conta Google real não foi reconectada; as credenciais pessoais não estão no pacote.

## Limites
A identificação depende dos perfis locais conhecidos. Uma instalação sem perfil correspondente exige cadastro manual; reconhecer um executável não confirma a existência de seus saves. A pasta ausente pode precisar ser criada ao abrir o jogo pela primeira vez ou depender de configuração específica do port. Não são inferidos formatos de save nem verificadas compatibilidades de conteúdo entre versões.

As raízes adicionais e os locais padrão compartilham o limite de pastas; árvores grandes podem ser parcialmente analisadas. O aviso de limite orienta analisar uma pasta mais específica. Não são atravessadas subpastas marcadas como links/junctions e continuam excluídas pastas técnicas como cache, build e versões inativas. Locais de rede/offline dependem do tempo de resposta do Windows durante a busca manual.

A configuração afeta a busca de ports. O catálogo geral continua verificando seus caminhos conhecidos. A preservação de backups, os conflitos e as limitações de publicação distribuída permanecem conforme os relatórios anteriores.
