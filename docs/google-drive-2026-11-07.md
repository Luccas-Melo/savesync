# SaveSync — integração direta com Google Drive — 07/11/2026

## Resultado

Integração OAuth 2.0 do Google implementada diretamente no executável Windows, sem Auth0, servidor próprio ou dependência do rclone para esse destino. A conta foi autorizada pelo usuário e o teste real de conexão, upload, download, integridade, cópia no servidor e remoção dos arquivos de diagnóstico passou. O teste real não sincronizou saves cadastrados e a configuração pessoal foi comparada antes/depois: permaneceu intacta.

## Como usar

Extraia todo o ZIP e abra Abrir SaveSync.bat. Em Configurações → Nuvem e sincronização, escolha Google Drive e clique em Salvar alterações. A autorização deste computador já está salva no perfil Windows; não é necessário refazer o login enquanto ela continuar válida. Use Testar destino salvo para verificar a conexão do destino selecionado.

Em outro computador, coloque/importar a credencial Desktop do mesmo projeto Google e use Conectar Google Drive. Cada computador precisa de sua própria autorização. Não copie tokens entre computadores.

O Google Drive passa a usar SaveSync_Data/Saves, com save atual separado por jogo e revisões em SaveSync_Data/Saves/backup. O destino anterior foi preservado e não foi migrado automaticamente. O acesso drive.file limita os arquivos visíveis ao aplicativo; a integração não adota automaticamente pastas antigas criadas por outro aplicativo/rclone.

## Implementação

- Novo transporte gdrive, persistido na configuração e reconhecido pela API, biblioteca, Nuvem e CLI.
- Navegador padrão, retorno em 127.0.0.1 com porta temporária, state aleatório e PKCE S256; limite de dez minutos para concluir o consentimento.
- Tokens protegidos por DPAPI para o usuário Windows e renovados com refresh token. Credenciais, tokens e códigos de autorização não são enviados ao frontend ou aos logs.
- Interface com importar/trocar credencial Desktop, conectar/reconectar, cancelar autorização e desconectar. Desconectar remove a autorização local e tenta revogá-la no Google, sem excluir backups.
- Requisições HTTPS com validação de certificado e redirecionamentos desabilitados. Os endereços de produção são fixos do Google; a troca por servidor de teste só é compilada nos executáveis de teste.
- Upload retomável em blocos de até 8 MiB, confirmação de tamanho e MD5. Uma falha é informada sem repetir indefinidamente a operação.
- Downloads usam arquivo temporário e verificam tamanho e MD5 antes de substituir o destino local.
- Cópia no servidor para o histórico; revisão existente diferente não é substituída. Duplicidades de nomes no Drive bloqueiam operações ambíguas.
- Falhas de autorização, rede ou cota não são interpretadas como nuvem vazia.
- Os controles anteriores de janela, logo com giro em Y, bandeja e perfis de ports permanecem.

## Verificação

- Drive simulado: OAuth PKCE, state inválido, criptografia DPAPI, refresh após 401, upload maior que um bloco, download corrompido, histórico imutável, arquivos vazios, nomes duplicados, travessia de diretório, erros 403, ausência de arquivo, cancelamento, consentimento recusado e desconexão.
- Motor completo com Drive simulado: dois envios, histórico e restore de uma revisão anterior, incluindo cópia de recuperação local.
- API e interface: autenticação obrigatória, importação validada, preservação de configuração ao rejeitar destino desconectado, estados de autorização, troca de destino e layout em 1366, 900 e 700 pixels.
- Regressão: test-savesync.cjs e test-api.cjs passaram, incluindo os destinos anteriores e a falha esperada quando rclone está ausente. Isso não equivale a um teste de rclone com um remote real.
- Teste real autorizado: seis verificações passaram somente com arquivos próprios em SaveSync_Data/Diagnostics; esses arquivos foram removidos.

A interface foi validada com uma ponte de navegador que simula os estados de consentimento; o backend foi testado separadamente com o motor completo simulado e com a conta Google real. Não foi realizado restore de saves pessoais na conta real.

## CLI e testes

Comandos: --google-drive-status, --google-drive-connect, --google-drive-disconnect e --google-drive-self-test. Os comandos Google independem de trocar o destino no config.json. O self-test cria somente arquivos próprios de diagnóstico e os remove ao concluir.

Testes reproduzíveis e instruções: app/tests/GOOGLE-DRIVE.txt. Credenciais reais e tokens não entram no repositório nem no pacote de distribuição.

## Conta Google e custos

O uso padrão da API do Drive é gratuito dentro das cotas, e os arquivos utilizam o espaço disponível na conta. Não há contratação de Auth0 nem de servidor. O aplicativo Google permanece sujeito às políticas e cotas do Google. Quando o projeto OAuth está em Testing, a autorização para esses escopos expira em sete dias; nesse caso use Reconectar. Publicação para uso amplo é uma configuração posterior do projeto Google.

Fontes primárias:
- https://developers.google.com/identity/protocols/oauth2/native-app
- https://developers.google.com/workspace/drive/api/guides/api-specific-auth
- https://developers.google.com/workspace/drive/api/guides/manage-uploads
- https://developers.google.com/workspace/drive/api/guides/limits
