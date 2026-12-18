# SaveSync — importação de backups ZIP
Atualizado em 09/11/2026.

## Uso
Abra os detalhes do jogo na Biblioteca ou Nuvem e encontre Importar backup ZIP. Escolha um arquivo ou digite seu caminho e clique em Conferir importação. Confira arquivos adicionados, alterados e removidos, marque a confirmação de que o backup pertence ao jogo e clique em Importar neste PC.

O ZIP deve conter os arquivos na estrutura relativa à pasta de saves cadastrada. Uma pasta extra envolvendo todo o backup não é removida automaticamente. O SaveSync não identifica de qual jogo é um ZIP arbitrário: essa conferência é responsabilidade de quem importa, com apoio da prévia.

## Preservação e nuvem
A prévia não modifica saves. O arquivo é copiado para uma cópia temporária estável antes de ser analisado. A confirmação vale por 10 minutos e depende dos arquivos locais e da cópia preparada continuarem válidos. Alterações posteriores no ZIP original não mudam a cópia já apresentada.

A importação preserva a pasta anterior como uma cópia de recuperação e modifica somente o save do jogo escolhido. O ZIP de origem é mantido. Nenhum backup na nuvem é enviado ou removido por essa importação.

Após importar, a sincronização do jogo permanece protegida, inclusive após reiniciar. Compare as versões e escolha explicitamente usar o save local ou o da nuvem antes de retomá-la.

## Limites e segurança
Apenas ZIP local em caminho absoluto de unidade Windows é aceito. Links, junctions, caminhos UNC e fluxos alternativos são recusados. O ZIP é aberto sem permitir escrita ou exclusão concorrente durante a cópia. O tamanho do arquivo é limitado a 2 GiB; os limites existentes de extração são 512 MiB por arquivo e 2 GiB descomprimidos no total, além dos limites de nomes e quantidade.

A mesma validação da restauração bloqueia traversal, caminhos absolutos internos, nomes reservados, arquivos criptografados, duplicações e aliases de nomes, links e corrupção. ZIP vazio é recusado para evitar apagar acidentalmente um save com um backup sem conteúdo.

A suíte dedicada cobre autenticação, entradas ambíguas, prévia sem mudanças, ZIPs maliciosos, caminhos com junction, origem somente leitura, confirmação falsa/reutilizada, alterações locais, falha ao persistir proteção, preservação da pasta anterior, bloqueio após reinício e confirmação da interface em telas largas e estreitas. Os testes usam somente dados artificiais.