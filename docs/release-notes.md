# Notas de release (SaveSync)

Textos sugeridos para as releases no GitHub. Substitua o corpo atual de cada uma.

## v0.1.5 — verificação de atualização mais estável

**Correção principal:** o app deixou de bater na API do GitHub a cada abertura. A
verificação agora é guardada em cache por 6 horas e, se o GitHub responder 403
(rate limit) ou cair de rede, o app usa o último resultado conhecido em vez de falhar.
Assim abrir o app várias vezes não mais gera erro 403 nem impede ver/atualizar.

**Também:** `.exe` de instalação silenciosa sai com código 0 (antes 1 por tentar
fechar o app em execução). Versão do CLI/logs corrigida para 0.1.5 (antes mostrava
0.1.2 em textos fixos).

**Instalar/atualizar:** `SaveSync-Setup-0.1.5.exe` (ou o `SaveSync-release-0.1.5.zip`).
O update automático dentro do app passa a funcionar mesmo com rate limit.

## v0.1.4 — checksums limpos + instalador sem exit 1

**Correção:** o `SHA256SUMS.txt` agora é gerado em LF sem BOM e o verificador de
integridade tolera CRLF/BOM. Isso resolve o erro "A verificação de integridade
falhou" ao atualizar.

**Também:** instalador com `CloseApplications=no` — instalação silenciosa sai com
código 0. CLI/logs agora dizem 0.1.4 (antes 0.1.2 em textos fixos).

## v0.1.3 — download do update segue redirecionamentos

**Correção principal:** o download da atualização agora segue os redirecionamentos
do GitHub (302 → release-assets). Antes ficava travado em 0% porque o arquivo vinha
vazio. Agora chega a 100% e instala.

**Também:** verificador de integridade tolera CRLF/BOM; cache de inspeção por jogo
(12h, invalidado quando algo muda) para abrir o app mais rápido; seção de versão e
atualizações em Configurações → Geral; comando `version`; `.exe` Inno Setup.

## v0.1.2 — primeiras funcionalidades de atualização e cache

**Novidades:** atualização automática (baixa o pacote, confere o SHA256 e substitui a
instalação), cache de inspeção de saves (abertura mais rápida), seção de versão em
Configurações, comando `version` na API, instalador Inno Setup e scripts de
publicação (build + pacote com SHA256SUMS + release no GitHub).