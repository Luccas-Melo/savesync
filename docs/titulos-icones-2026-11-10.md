# Títulos e ícones — 10/11/2026

Correção direcionada aos títulos genéricos do Switch e aos ícones do histórico. A detecção de emuladores foi preservada: o usuário confirmou que todos já aparecem.

## Comportamento

- A interface mostra o nome do jogo, sem identificadores de título, nome do emulador ou perfil anexados. Identificadores permanecem internos para preservar os backups existentes.
- Catálogo local com 29.446 títulos resolve nomes sem depender da rede ao iniciar. Entre os casos corrigidos estão Mario Tennis Aces e Nintendo Switch Sports. Se não houver correspondência, o app informa que o jogo não foi identificado; não inventa um título.
- É possível cadastrar saves de perfis diferentes com o mesmo título. O caminho separa os cadastros, com identificadores internos distintos. Repetir o mesmo cadastro não duplica o jogo.
- O histórico busca o ícone oficial de aplicativo do Steam e o ícone da Nintendo eShop. Não usa capas como substitutos desses ícones.
- Ícones locais do próprio jogo (PS3/PS4, Cemu e Wii) podem ser usados. Um jogo emulado sem imagem disponível não recebe o ícone do executável do emulador.
- Imagens são convertidas para PNG 64×64 e armazenadas no perfil local. Ícones já obtidos funcionam sem internet. A preferência de metadados online é respeitada.

## Proteções e limites

Requisições HTTPS aceitam apenas provedores e caminhos conhecidos, sem redirecionamento, com limites de tempo, tamanho e dimensões. O catálogo é limitado e validado. Cache utiliza arquivos temporários e substituição atômica; pastas de cache com redirecionamento de sistema de arquivos são recusadas. A API continua exigindo autenticação local.

Nem todo jogo possui ícone oficial disponível nos provedores suportados. Ausência de correspondência resulta em imagem neutra, não em capa incorreta. Não foram alterados os saves nem as credenciais pessoais durante a validação.

## Fontes e manutenção

- Catálogo de metadados: https://github.com/blawar/titledb — licença MIT incluída em TITLEDB-LICENSE.txt. Imagens pertencem aos respectivos publicadores.
- Steam: https://steamcommunity.com/app/620 — imagem de `apphub_AppIcon`.
- Nintendo: https://www.nintendo.com/us/store/products/nintendo-switch-sports-switch/

O script `app/tools/make-switch-catalog.mjs` converte o JSON de metadados US.en.json em TSV. O pacote inclui apenas o catálogo reduzido, nunca o JSON completo, ROMs ou chaves. Mantenha switch-catalog.tsv e TITLEDB-LICENSE.txt junto dos executáveis.

## Validação desta entrega

- Friendly titles; no IDs/profile suffixes; read leaves config unchanged
- Editing visible title preserves stored identity and backup ID
- Same title in two profiles; unique internal IDs; idempotence; path duplication rejected
- steam: official Steam icon, 64x64
- switch: official Nintendo eShop icon, 64x64
- aces: official Nintendo eShop icon, 64x64
- Official icon cached for offline use
- Individual game without artwork does not use emulator executable icon
- Promotional banner rejected instead of being used as game icon
- Local game ICON0.PNG supported offline
