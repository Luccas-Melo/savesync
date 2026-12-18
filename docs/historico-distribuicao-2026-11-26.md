# SaveSync — histórico e distribuição — 26/11/2026

Ícones e nomes dos jogos cadastrados no Histórico abrem os detalhes correspondentes na Nuvem. Navegação por teclado e foco visível; ícones com cantos arredondados. Registros de jogos já removidos permanecem como texto, sem apontar para outro jogo de nome parecido.

## Instalação e atualização
Extraia o ZIP completo e execute Instalar ou atualizar.bat. O instalador por usuário verifica SHA-256, recusa arquivos alterados, destinos desconhecidos e caminhos inseguros. Copia para LocalAppData/Programs/SaveSync/app, cria atalhos e mantém a versão anterior numa pasta previous. Encerre o aplicativo pela bandeja antes de atualizar. Não usa privilégios de administrador nem altera os saves, a configuração ou a autorização do Google Drive.

Também é possível continuar usando Abrir SaveSync.bat diretamente na pasta extraída. Gerar diagnostico.bat produz um relatório na área de trabalho com componentes, integridade, assinatura e disponibilidade do WebView2; não inclui credenciais, configurações, nomes de jogos ou caminhos de saves. Quando o registro não puder ser consultado, o diagnóstico informa indisponibilidade.

## Validação e limites
17 verificações de interface passaram; 8 verificações de distribuição passaram no Windows PowerShell padrão e no PowerShell 7, com dados isolados. As verificações incluem corrupção, atualização, preservação da versão anterior, destino desconhecido, traversal, duplicatas e componente ausente.

O executável continua sem assinatura Authenticode. Os hashes detectam corrupção; não autenticam a origem de um pacote adulterado junto com sua lista de hashes. Uma assinatura confiável requer um certificado de assinatura de código do projeto.

O plano funcional está implementado. Continuam em aberto a assinatura e os aprofundamentos de segurança documentados: fuzzing prolongado com sanitizadores, falhas de energia, corridas envolvendo links, contas Windows distintas e ambientes corporativos. Não se declara ausência de vulnerabilidades nem conclusão de uma auditoria externa.
