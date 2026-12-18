# SaveSync — aparência e Google Drive — 07/11/2026

Logo oficial do Google Drive incluída localmente no painel de conexão, botão de conectar/reconectar, seletor de destino (opção e seleção) e cabeçalho da página Nuvem. As cores da marca são preservadas nos temas.
Fonte do recurso: https://developers.google.com/workspace/drive/api/guides/branding
Recurso: https://www.gstatic.com/images/branding/productlogos/drive_2026/v2/web-64dp/logo_drive_2026_color_2x_web_64dp.png
Google Drive é uma marca registrada do Google. O uso da marca segue as permissões do Google.

## Personalização
- Cor personalizada por seletor e código HEX validado, além das cores predefinidas.
- Espaçamento confortável ou compacto; tamanho de textos e controles preservado.
- Cantos padrão, discretos ou arredondados nos componentes que utilizam os tokens do design system; não altera a janela nativa.
- Velocidade normal, suave ou rápida para transições de páginas, painel lateral e modais. Movimentos reduzidos continuam prioritários. Loading e indicadores de progresso mantêm seus ritmos próprios.
- Restaurar aparência padrão redefine apenas tema, contraste, escala, cor, movimento, espaçamento, cantos e velocidade. Não muda destino, autorização, jogos ou retenção.
- Preferências mantidas no perfil da interface. Cor de destaque e alto contraste agora persistem explicitamente.

## Validação
Build Vite e lint sem erros ou avisos. Oito grupos de testes de interface em navegador Chromium isolado, sem acesso ao agente pessoal, confirmam marca incluída, validação HEX, persistência, navegação de seletor por teclado, movimentos reduzidos, ausência de transbordamento horizontal em 1366/900/700 px, temas e restauração dos padrões. Capturas em outputs/appearance-2026-11-07 no workspace.
Conexão, biblioteca e preferências de sincronização foram simuladas nos testes de interface. OAuth real, sincronização e gestos da janela nativa não foram retestados nesta rodada, pois não foram modificados.
A versão anteriormente aberta não foi encerrada nem substituída em execução. Reinicie usando o novo pacote para carregar esta interface.

As proteções de conflitos e retomada do release anterior permanecem; as limitações do protocolo distribuído descritas em docs/confiabilidade-2026-11-07.md continuam aplicáveis.
