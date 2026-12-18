# SaveSync — prévia e limpeza do histórico
Atualizado em 09/11/2026.

Nos detalhes de cada jogo, Histórico e espaço permite analisar revisões antigas, revisar candidatas e confirmar a limpeza com consentimento explícito. A análise não apaga arquivos.

As regras salvas de quantidade, idade e tamanho orientam a prévia. O save atual e a revisão anterior mais recente ficam protegidos. Os tamanhos apresentados são lógicos, antes da compressão, e não representam espaço físico ocupado ou liberado no Google Drive.

A confirmação expira e é invalidada se o destino, regras ou histórico mudarem. Metadados inconsistentes, nomes inseguros e cópia protegida ausente ou corrompida bloqueiam a limpeza. A operação registra primeiro as revisões pendentes de exclusão. Falhas parciais conservam esse registro para nova tentativa, inclusive após reiniciar.

A limpeza só alcança revisões conhecidas do jogo selecionado. Arquivos desconhecidos, saves locais e cópias locais de recuperação não são apagados por ela. Não existe transação distribuída entre computadores; evite mudanças simultâneas do mesmo histórico por clientes antigos.

A suíte dedicada contém 12 grupos de teste, incluindo confirmação inválida, alteração de destino, índices malformados, falhas de escrita/exclusão, retomada e proteção da revisão recuperável.