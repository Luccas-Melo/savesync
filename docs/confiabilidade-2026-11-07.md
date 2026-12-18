# SaveSync — conflitos, retomada e tráfego — 07/11/2026

## Resultado

Conflitos detectados agora interrompem a sincronização automática e não podem ser ignorados apenas por forçar upload/download. Os botões já existentes nos detalhes permitem escolher a versão local ou a da nuvem, vinculando a decisão à revisão mostrada. Se outra revisão aparecer enquanto a tela está aberta, a escolha antiga é recusada e os detalhes são atualizados.

Uploads do Google Drive agora mantêm sessão e cópia temporária do arquivo para continuar após falha de rede, encerramento abrupto do processo ou reinício. A quantidade de bytes recebidos é consultada no servidor; blocos confirmados não são enviados novamente. O espelho de compatibilidade usa cópia no servidor, eliminando a segunda transmissão do mesmo ZIP pelo computador. O formato das pastas e do histórico foi preservado.

## Como usar

Encerre uma versão anterior por Sair na bandeja, extraia todo o ZIP e abra Abrir SaveSync.bat. A configuração e a autorização Google existentes são reutilizadas. O destino atual não foi trocado automaticamente.

Quando aparecer Conflito encontrado, abra os detalhes e escolha Usar save local ou Usar save da nuvem. A escolha local arquiva a versão anterior da nuvem antes de publicar. A escolha da nuvem preserva o trabalho local em uma cópia de recuperação antes de substituir a pasta. Se essa cópia falhar, o download não substitui seus arquivos.

Uma sincronização interrompida será retomada na próxima tentativa se a autorização e o arquivo continuarem correspondendo à sessão. Conteúdo diferente inicia uma transferência diferente; sessão expirada inicia uma nova sessão. O app não publica um arquivo sem confirmar tamanho e checksum.

## Mudanças no código

- Novo estado real conflict, apresentado na biblioteca, detalhes e API. Uma instalação com saves locais e sem base conhecida exige escolha antes de substituir um save existente na nuvem.
- Resolução explícita com expectedRevision, revalidação antes do envio e após arquivar o histórico. A CLI oferece --resolve-conflict <id> <local|cloud> <revisão-remota>.
- Cópias locais de conflito com nomes únicos. Uma pasta vazia no primeiro uso não gera uma cópia de conflito falsa.
- Downloads não utilizam silenciosamente um espelho antigo quando existe uma revisão publicada mas seu payload está ausente ou inacessível.
- Sessões de upload e registros de atualização do espelho protegidos por DPAPI. Cópias temporárias do payload ficam no perfil do usuário em drive-transfers; são arquivos de trabalho locais, não backups remotos adicionais.
- A identidade da transferência é vinculada à autorização e ao conteúdo. Renovar o access token mantém essa identidade; reconectar outra autorização não reutiliza uma sessão antiga inadvertidamente.
- Consulta do Range recebido, tratamento de resposta final perdida, recuperação de cópia temporária parcial e limpeza da sessão após confirmação de integridade. O protocolo segue a [documentação de uploads do Drive](https://developers.google.com/workspace/drive/api/guides/manage-uploads).
- Tentativas limitadas para leituras/remoções idempotentes e recuperação de upload, com espera progressiva e jitter em falhas transitórias e limites da API. Criações de arquivos não são repetidas cegamente. Referência: [tratamento de erros](https://developers.google.com/workspace/drive/api/guides/handle-errors).
- Cópia do ZIP no servidor para manter o espelho. O registro local é gravado antes da cópia, permitindo recuperar resposta perdida, troca de nome interrompida ou processo encerrado. A versão principal e o histórico não dependem dessa troca de nomes.
- Operações longas de sync/restore não vencem o prazo de resposta da interface enquanto o backend continua trabalhando. A janela permanece em sua própria thread.

## Verificações concluídas

31 verificações do Drive simulado passaram: OAuth, DPAPI, refresh, integridade, arquivos vazios, nomes duplicados, limites 429, respostas de blocos/final perdidas, retomada após reinício, morte abrupta do processo, sessão expirada, payload alterado, estágio local parcial, espelho e recuperação da cópia no servidor. O motor completo também realizou sync, histórico e restore.

13 verificações de conflito passaram com dados de três dispositivos e uma instalação vazia: preservação das duas versões, bloqueio de força genérica, revisão desatualizada, escolha local/nuvem, falha da cópia de recuperação, restore, primeira sincronização e resolução pela interface. Uma nuvem alterada enquanto o diálogo estava aberto foi preservada até uma escolha atualizada.

Os testes existentes test-savesync.cjs e test-api.cjs também passaram, incluindo histórico, restore e os destinos anteriores. Rclone sem binário continua retornando falha; não foi testado um remote rclone real nesta rodada.

O teste real autorizado do Google Drive confirmou envio, leitura verificada, cópia no servidor e substituição do espelho. Utilizou somente arquivos próprios em Diagnostics, removidos ao final. A configuração pessoal foi comparada antes/depois e permaneceu intacta. Nenhum save pessoal foi enviado, restaurado ou alterado para testar.

## Medição atual nesta máquina

Biblioteca sintética de um jogo, sem sincronização automática; amostras de aproximadamente cinco segundos após estabilização. Perfil novo significa perfil WebView2 novo, sem limpar cache do Windows ou reiniciar a máquina. Não é um comparativo controlado com a versão anterior.

| Cenário | Processos medidos | Memória privada comprometida | CPU do conjunto / máquina | Biblioteca visível |
|---|---:|---:|---:|---:|
| Agente minimizado | 1 | 3.11 MiB | 0.00% | — |
| Janela com perfil novo | 7 | 218.10 MiB | 0.08% | 5.43 s |
| Janela com perfil reutilizado | 7 | 212.63 MiB | 0.10% | 2.78 s |

O agente não apresentou aumento mensurável de tempo de CPU ou bytes de I/O na amostra. A biblioteca respondeu pela API em aproximadamente 32–30 ms nesses cenários locais. Memória privada comprometida não é o mesmo que RAM residente; somar working sets pode contar páginas compartilhadas mais de uma vez. Os contadores de I/O incluem operações do processo e IPC, não medem exclusivamente leitura física de disco. Dados brutos: benchmark.json na pasta de evidências.

Nos testes do motor com Drive simulado, cada revisão enviou um único ZIP em vez de dois; o espelho foi copiado no servidor. Isso reduz a transmissão do payload pelo computador, mas mantém as duas representações remotas de compatibilidade. Não foi feita deduplicação por blobs nem migração do histórico.

## Escopo e limites

A proteção cobre divergências detectadas, decisões antigas da interface e rechecagem da revisão antes de publicar. O formato atual ainda não oferece uma transação distribuída atômica entre vários objetos para computadores publicando exatamente ao mesmo tempo; essa garantia exige uma evolução própria do protocolo. Não há promessa de resolver toda corrida possível entre dispositivos.

As sessões de upload dependem da validade concedida pelo Google. Para um projeto OAuth em Testing, pode ser necessário reconectar após a expiração da autorização. Credenciais e tokens não são incluídos no ZIP. O catálogo de jogos, monitoramento de processos e deduplicação do histórico ficam fora desta rodada de mudanças.
