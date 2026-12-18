# SaveSync — plano de evolução
Atualizado em 09/11/2026.

## Ordem das entregas
1. Segurança e regressão: primeira rodada implementada nesta versão. Repetir a bateria nos componentes afetados em cada entrega. A revisão encontrou geração alternativa previsível de token e validações diferentes entre prévia e extração; esses pontos foram corrigidos antes de ampliar funcionalidades.
2. Detecção: ampliada para emuladores e saves em outras unidades, com escolha manual para caminhos desconhecidos. A seção de perfis pessoais foi retirada da interface por solicitação do usuário; compatibilidade dos dados antigos preservada. Ver ux-emuladores-sons-2026-11-09.md.
3. Comparação de conflitos: implementada. Consulta explícita da revisão atual, diferenças por conteúdo, tamanhos, datas locais e publicação remota, dispositivos, busca/filtro e indicação de resultados limitados. Mantém escolha da versão completa e confirmação existente. Detalhes em comparacao-arquivos-2026-11-09.md.
4. Gestão de histórico e limpeza: implementada com prévia, confirmação, proteção da revisão anterior e retomada de exclusões parciais. Tamanhos lógicos antes da compressão. Ver limpeza-previa-2026-11-09.md.
5. Importação externa: implementada. Escolha manual de ZIP, cópia estável, validação, prévia e confirmação. Importação local com preservação da pasta anterior e sincronização protegida até decisão explícita. Ver importacao-zip-2026-11-09.md.
6. Distribuição: instalador, atualização preservando dados/configuração, diagnóstico simples e revisão da assinatura dos binários.

## Bateria de segurança por entrega
- API: autorização de todos os comandos privilegiados, permissões do Windows, credenciais inválidas, pedidos concorrentes, JSON inválido/ambíguo e limites de profundidade/tamanho.
- Arquivos: traversal, caminhos absolutos/UNC/ADS, nomes reservados, aliases de caixa/separadores, UTF-8 inválido, duplicação, links, arquivos corrompidos, limites de tamanho e contagem.
- Preservação: save anterior intacto em falhas, confirmação invalidada por alterações, revisão remota desatualizada, proteção da recuperação offline após reinício.
- Interface: conteúdo não confiável renderizado como texto, confirmação de ações, responsividade e ausência de regressão visual.
- Google Drive: PKCE/state, tokens protegidos por DPAPI, erros/revogação, integridade e retomada, usando servidor simulado. Manter credenciais reais fora do pacote e dos relatórios.
- Dependências e entrega: avisos conhecidos do frontend, revisão das dependências nativas incorporadas, build de produção, extração do pacote e hashes.

## Aprofundamentos pendentes
Fuzzing prolongado dos parsers nativos com sanitizadores; saturação de clientes inativos e falhas de energia; testes de corrida com troca de links durante a operação; revisão específica de navegação/permissões do WebView2 e argumentos do rclone; testes adicionais em contas Windows distintas e ambientes com antivírus/rede corporativa. A primeira rodada não substitui esses testes nem uma auditoria externa.

## Correção de detecção — 10/11/2026
Busca prioritária e identificação de saves individuais implementadas. Ver emuladores-jogos-2026-11-10.md. Cartões compartilhados e caminhos desconhecidos exigem revisão manual.


## Títulos e ícones — 10/11/2026

Concluído: nomes Switch por catálogo local, interface sem IDs e sufixos de perfis, ícones oficiais Steam/Nintendo, cache offline e fallback para ícone local do próprio jogo. Preservados os IDs antigos e a detecção de emuladores. Dez verificações de regressão passaram. Pacote extraído e conferido por CRC e SHA-256.

Pendente: ampliar fontes oficiais e resolver títulos ainda ausentes no catálogo. Nunca usar capa ou banner como substituto de ícone.


## Mídias e seleção em lote — 10/11/2026

Concluído: catálogo Nintendo com descrição, capas e fundos; correção da classificação de jogos emulados; fila e retentativas dos ícones; pausa após HTTP 429; sanfonas animadas nos detalhes e atividades; Adição rápida compacta com checkbox padrão, Shift e seleção de resultados filtrados.

Validação: 23 verificações de interface, mídia Nintendo e regressão; imagens oficiais acessíveis; pacote extraído com CRC/SHA conferidos, sem credenciais pessoais. Limite: ampliar fontes para jogos ausentes do catálogo; bloqueios temporários dos provedores são respeitados.


## Histórico e distribuição — 26/11/2026

Implementados: histórico clicável com ícones arredondados; instalação/atualização por usuário com conferência de integridade e preservação da versão anterior; diagnóstico sem credenciais. Ver historico-distribuicao-2026-11-26.md e o relatório correspondente.

Assinatura Authenticode: binários ainda não assinados; depende de certificado do projeto. Permanecem abertos os aprofundamentos de segurança já listados acima. O plano funcional não deve ser confundido com certificação de segurança ou validação em todos os ambientes.
