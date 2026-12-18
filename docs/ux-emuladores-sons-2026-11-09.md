# SaveSync — interface, emuladores e sons
Atualizado em 09/11/2026.

## Alterações
- Removida a seção de perfis pessoais da interface. Configurações antigas continuam compatíveis.
- Detalhes na Nuvem recebem animação de entrada; histórico, recuperação local e limpeza ocupam seções separadas, inclusive em telas estreitas.
- Fechar para a bandeja oculta a mesma janela. Abrir janela preserva página, formulário não salvo e rolagem enquanto o processo continuar ativo.
- Remover do SaveSync exige confirmação e remove somente o cadastro. Saves locais, cópias na nuvem e recuperação são preservados.
- Histórico usa o ícone real do executável quando localizado, com símbolo neutro quando indisponível. Não usa capa como ícone.
- Banners priorizam arte horizontal da Steam e mantêm proporção fixa. Ports sem arte horizontal própria podem usar recorte da imagem disponível.
- Detecção procura instalações e pastas conhecidas em unidades fixas e removíveis. O disco virtual do Google Drive não entra na busca automática. Pastas personalizadas podem ser escolhidas manualmente.
- Adicionados diretórios de saves de PCSX2, RPCS3, Dolphin, RetroArch, PPSSPP, DuckStation, Cemu, Project64 e emuladores de Switch. Encontrar um emulador não equivale a catalogar cada ROM. Quando não há caminho seguro conhecido, o usuário escolhe a pasta de saves; ROMs não são tratadas como saves.
- Executáveis desconhecidos encontrados numa pasta escolhida podem ser adicionados após selecionar seus saves.

## Sons
Os quatro MP3 fornecidos são incluídos no pacote: abertura, primeiro envio de um novo jogo, toast e erro. A reprodução usa uma fila nativa do Windows. Configurações oferece ativação e volume. Voltar da bandeja não repete o som de abertura.

## Validação e limites
Os testes usam pastas e agentes isolados, sem sincronizar saves pessoais nem alterar a conta real do Google Drive. A bateria inclui autenticação, preservação de arquivos ao remover cadastro, preferências, extração de ícone, detecção em outra unidade, leitura dos quatro MP3 e interface responsiva. Consulte os relatórios de execução para o resultado final da rodada.
A busca é limitada para manter o aplicativo responsivo; instalações fora das pastas conhecidas podem exigir escolha manual. Não há garantia de arte própria para cada mod ou port.