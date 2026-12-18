# SaveSync — primeira rodada de segurança — 09/11/2026

## Correções
A API deixou de gerar um token previsível quando o gerador criptográfico do Windows falha. A falha agora não fornece credencial utilizável. Tokens precisam de 32 caracteres hexadecimais minúsculos e comparação exata; valores vazios não autenticam. A criação inicial é serializada e usa arquivo novo com permissões explícitas para o usuário atual e SYSTEM. Um token existente inválido é preservado e a autenticação falha; não é substituído silenciosamente.

O pipe da API agora usa permissões explícitas do usuário atual/SYSTEM e PIPE_REJECT_REMOTE_CLIENTS. Isso não isola o aplicativo de programas maliciosos que já executem como o mesmo usuário e possam ler seus arquivos. O token continua sendo uma credencial local, não um mecanismo de autenticação entre contas de um serviço.

Pedidos da API são validados antes do dispatcher: um único objeto JSON completo, UTF-8 válido, tamanho inferior a 8192 bytes, profundidade limitada a 32, sem chaves duplicadas/escapadas, NUL escapado ou sintaxe inválida. Chaves da API são os nomes simples documentados; strings de valores continuam aceitando escapes JSON normais.

Prévia e extração agora compartilham a validação da estrutura inteira do ZIP antes de criar arquivos. São recusados caminhos perigosos, nomes especiais do Windows (inclusive COM/LPT com dígitos sobrescritos), NUL, UTF-8 inválido, aliases por caixa Unicode ou separadores, duplicatas e conflitos arquivo/pasta, links Unix e entradas criptografadas. Extração recusa ancestrais com reparse points e cria arquivos sem sobrescrever arquivos ou hardlinks preexistentes. A substituição continua preparando uma pasta separada e preservando a original.

Limites: 512 MiB por arquivo, 2 GiB descompactados por ZIP, 4096 entradas e nomes internos abaixo de 256 bytes. A criação de novos backups respeita os limites equivalentes. Backups antigos acima desses limites são recusados; não são apagados. Essas mudanças não garantem proteção contra todas as corridas de um processo hostil com o mesmo usuário.

## Testes e evidências
A bateria está em app/tests/test-security.cjs, com compilação por app/tests/build-security-tests.cjs e fixture nativa app/tests/fixtures/security-driver.c. Todos os dados são criados em pastas isoladas; o teste recusa executar a parte de API quando encontra outro agente aberto.

A execução com interface cobre 41 grupos: geração criptográfica e sua falha simulada, ACL real do pipe, primeira criação concorrente, credencial inválida, 32 famílias de comandos sem autorização, sintaxe hostil, ZIPs válidos e maliciosos, links, integridade e renderização real de nome com código malicioso. Os relatórios ficam em outputs/security-2026-11-09 no workspace escolhido.

Também passaram as regressões da API, conflitos, prévia de restauração e recuperação offline. A consulta npm audit do frontend retornou zero avisos conhecidos nesta data; isso não verifica miniz, SDK WebView2, Windows ou todas as vulnerabilidades possíveis. Os testes do Google Drive usam conta/servidor simulados e não alteram a autorização pessoal.

## Execução
Com o app já compilado, execute node app/tests/run-security-checks.cjs. SAVESYNC_TEST_WORKSPACE define uma pasta de evidências e SAVESYNC_PLAYWRIGHT_MODULE aponta para o módulo Playwright, com Chromium instalado, para incluir os testes da interface. Sem esse módulo, a parte visual é explicitamente indicada como não executada. As opções --audit e --with-drive incluem consulta das dependências e compilação/testes simulados do Drive. Não execute a bateria contra o perfil real do usuário.

O roteiro e os testes mais profundos ainda pendentes estão em plano-evolucao-2026-11-09.md. Esta rodada é uma verificação automatizada com correções específicas, não uma garantia de ausência de vulnerabilidades.

Resultado final: execução integrada aprovada, incluindo interface; 41 grupos de segurança e 34 grupos simulados do Google Drive aprovados. Build Windows x64/frontend e lint concluídos. Credenciais pessoais e substituições de endpoints de teste são verificadas antes da entrega.
