# Mídias, histórico e seleção em lote — 10/11/2026

## Correções

Jogos executados por Ryujinx/Cemu e outros emuladores não são mais tratados como se fossem o próprio emulador na busca de informações. Marcas tipográficas são retiradas apenas da consulta à Wikipédia. Nomes e identificadores de backups permanecem preservados.

O catálogo Nintendo inclui 29.446 registros com descrições, distribuição, lançamento, categorias e referências a imagens oficiais. Um índice pequeno localiza apenas o registro solicitado; não é necessário consultar a internet para descobrir essas informações. Capas e fundos utilizam imagens diferentes quando disponíveis. Imagens verticais mantêm a proporção, com preenchimento de fundo, dentro do enquadramento horizontal do aplicativo.

Ícones no histórico passam por uma fila de até três pedidos simultâneos, somente quando próximos da área visível. Eventos repetidos do mesmo jogo compartilham o pedido e o resultado. Falhas temporárias têm novas tentativas e deixam de ficar gravadas permanentemente na sessão. Ao voltar ao aplicativo ou recuperar a conexão, ícones ausentes podem ser consultados novamente. O backend respeita uma pausa de dois minutos quando a Steam responde com excesso de pedidos (HTTP 429).

## Interface

- Histórico de versões, espaço do histórico, cópias locais e importação ZIP usam a mesma sanfona animada nos detalhes da Nuvem e no painel lateral.
- As seções recolhidas saem da navegação por teclado. O conteúdo já aberto é preservado ao recolher. A preferência de animações reduzidas é respeitada.
- A Adição rápida tem filtros mais compactos, menos explicações permanentes e detalhes da busca recolhidos.
- Checkbox padrão com animação, estado parcial, foco visível e suporte à tecla Espaço.
- Shift seleciona um intervalo. Selecionar todos afeta os resultados filtrados, preservando seleções fora do filtro. Desmarcar retira o jogo da fila.
- Formulários da fila ficam em sanfonas individuais. Um erro de cadastro abre o formulário correspondente.

## Validação

Compilação Windows GUI/CLI e build da interface concluídos. Testes automatizados verificaram seleção por Shift, marcar/desmarcar todos, filtro e seleção parcial, teclado, animações reduzidas, detalhes na página e painel lateral, layout a 700 px, fila de ícones e recuperação de falha transitória. Regressões de títulos, identificadores de perfis, cache offline e ícones locais também passaram.

Dois jogos Switch foram conferidos no backend isolado: Mario Tennis Aces e Nintendo Switch Sports retornaram descrição, distribuição, capa e fundo corretos. As quatro referências de imagens responderam HTTP 200 no CDN oficial Nintendo. Os testes usaram configurações e pastas fictícias; nenhuma sincronização ou restauração de saves pessoais foi executada.

Os limites existentes de HTTPS, tamanho de imagem, fontes autorizadas e autenticação local foram preservados. O leitor de mídia recusa arquivos redirecionados, índices excessivos, offsets fora do limite, registros truncados e JSON inválido. A interface mostra descrições como texto, sem inserir HTML do catálogo na página.

## Limites e manutenção

Jogos ausentes do catálogo dependem da disponibilidade das outras fontes. Não há garantia de imagem oficial para todos os títulos. Bloqueios temporários da Steam são respeitados; o app usa o cache ou o ícone disponível do executável, sem substituir o ícone de um jogo emulado pelo ícone do emulador.

Mantenha `switch-media.idx`, `switch-media.bin`, `switch-catalog.tsv` e `TITLEDB-LICENSE.txt` junto aos executáveis. O catálogo local não inclui ROMs, saves ou chaves. As imagens continuam sendo obtidas dos servidores de seus publicadores quando a busca online está ativada.

Atualização reproduzível: `node app/tools/make-nintendo-media.mjs US.en.json app/data`. Fonte dos metadados: https://github.com/blawar/titledb (MIT). Imagens e textos pertencem aos respectivos publicadores; consulte a licença e as atribuições incluídas. O JSON completo usado para gerar o índice não é incluído na distribuição.
