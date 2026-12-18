# Validação da versão 0.57

Testes locais em 18/12/2026, Windows 11 de 64 bits e Money 99 PT 7.00.0723 de 32 bits. Foram usadas uma instalação isolada e uma cópia de base sintética; o computador do cliente não foi utilizado.

## Correção

A 0.56 introduzia linhas adicionais abaixo dos rótulos. A revisão de Thiago identificou desalinhamentos e suspendeu sua distribuição. A 0.57 substitui esse layout por uma barra lateral mais larga, mantendo as posições verticais nativas de rótulos, valores, instruções, botões e divisórias. A grade e o cabeçalho Visualizar são deslocados para a direita. A largura dos valores considera a fonte nativa. A navegação da 0.56 foi preservada.

## Verificações aprovadas

- `build.cmd` completo com C++ x86, `/W4 /WX`: cálculo, datas, fluxo, exibição, controles nativos, layout, recuperação sem duplicação, lançador e instalador.
- Teste de layout: nenhuma linha adicional; coluna numérica comum; espaço para valor negativo elevado; divisórias com altura normalizada pelo controle nativo; aplicação repetida sem acumular deslocamento; redimensionamento e restauração; valores e parâmetros encaminhados integralmente ao formatador nativo.
- Atualização isolada do instalador 0.56 para 0.57; a DLL instalada tem o mesmo SHA-256 do arquivo compilado.
- No Money real com executável recebido de Joel e componentes apenas na pasta System: barra passou de 144 para 227 pixels a 100% de escala. Em 800×600 e maximizada, os seis textos monetários foram preservados, assim como as posições verticais originais; rótulos e valores ficaram na mesma linha e as divisórias não invadiram a grade.
- Valores conferidos: depósitos 0,00; pagamentos 1.200,00; saldo inicial 123.456.789.012,45; compensado 123.456.787.812,45; extrato 123.456.789.012,46; diferença -1.200,01.
- Ao adiar a conciliação, a grade voltou à posição horizontal nativa de 144 pixels.

- Regressão no Money real maximizado: três parcelas de R$ 100,00 no cartão com vencimentos mensais e três na conta corrente a cada 30 dias. A conferência mostrou 33,33 + 33,33 + 33,34 e fevereiro bissexto. Após fechar e reabrir, o editor nativo confirmou os seis registros, Número 15/12/2026, datas, valores, favorecidos e observações originais.

## Escopo e limites

As capturas foram feitas no próprio Money em uma área de trabalho isolada, pelo PrintWindow. Algumas capturas imediatamente após redimensionar omitiram textos de controles nativos; os textos internos permaneceram corretos e uma nova captura mostrou o painel completo. A evidência de detalhe foi recortada dessa captura, sem redesenhar o conteúdo. Este ensaio não substitui o teste visual na máquina do cliente, em outras escalas de tela ou bases.

Na janela de 800×600, o editor nativo deixa o campo Montante estreito e sem espaço vertical para o campo Parcelas. O comportamento de ocultar a extensão nesse caso já existia e não foi alterado nesta correção da conciliação; os testes de lançamento usam a janela maximizada.

Uma tentativa de atualização coincidiu com o mutex do teste automatizado do instalador e foi recusada. Após a suíte terminar, a atualização passou. Houve uma tentativa de parcelamento com editor pequeno e outra invalidada por concorrência entre dois comandos da própria bancada; esses ensaios não foram contados como aprovação.

O teste genérico do lançador desta execução não recebeu as três referências de compatibilidade, e registrou essa parte como não executada. A execução real desta versão usou a cópia de Joel já validada. A confirmação anterior da Bitdefender se refere ao lançador da 0.51; não certifica o binário 0.57.

## Instalador

`Instalar-Money-100-0.57.exe`

SHA-256: `156d06a94f4280dd36e16160aa29d90541fc9f3b894f2af07302e0a352df94cd`
