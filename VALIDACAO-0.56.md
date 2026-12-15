# Validação da versão 0.56

Validação local em 15/12/2026, em Windows 11 de 64 bits, com Money 99 em português 7.00.0723 de 32 bits. Os testes reais usaram instalações de teste e cópias de uma base sintética. Não foi utilizado o computador do cliente.

## Alterações

- A abertura de uma conta aplica a ordem crescente de data e seleciona a primeira transação, trazendo-a para o início da área visível. O filtro é preservado. A navegação e os rascunhos do usuário são respeitados.
- Os seis campos monetários da conciliação ocupam linhas inteiras do painel lateral. O formatador e os cálculos originais do Money são mantidos.
- O texto dos controles é reaplicado quando eles mudam de posição, para atualizar a pintura após redimensionar.

## Verificações aprovadas

- Compilação x86 com avisos tratados como erros e suíte completa de cálculo, datas, conferência, exibição, integração, recuperação, lançador e instalação.
- Testes automatizados das três cópias verificadas do executável e dos componentes ausentes, alterados ou divergentes na raiz e na pasta System.
- Testes da navegação, preservação do filtro, proteção de rascunhos, recriação da janela e passagem integral dos valores ao formatador nativo.
- No Money real, instrumentação de teste aplicou a ordem por Número e simulou uma nova entrada na conta. A extensão retornou à ordem por Data, seleção 0 e primeira linha visível 0, preservando o filtro.
- No instalador final, três parcelas de R$ 100,00 no cartão com vencimentos mensais, e três parcelas na conta corrente com intervalo de 30 dias. As conferências mostraram Número, Data e Valor, incluindo fevereiro bissexto.
- Após fechar e reabrir, leitura dos seis registros pelo editor nativo confirmou Número, Data, Favorecido, Valor e Memo. O acréscimo foi de exatamente três registros em cada conta.
- Conciliação com extrato de R$ 123.456.789.012,46 e valores existentes compensados. Os textos mostraram todos os dígitos e a diferença manteve os centavos corretos. Marcar e desmarcar um pagamento também recalculou o saldo corretamente em teste real durante o desenvolvimento.
- Em janela 800 × 600, a posição dos campos, os textos internos e o acesso aos botões foram preservados. A volta a uma conta com rolagem retornou da posição 22 para a posição 0 e selecionou a transação mais antiga, de 25/11/2026.
- Atualização isolada da 0.55 para a 0.56, preservando arquivo financeiro, backup e histórico.
- ZIP conferido, com instalador idêntico ao arquivo validado e sem binários do Microsoft Money ou bases financeiras.

## Limites e conferência pendente

A entrada de montantes mantém o limite nativo de 14 dígitos no total, incluindo centavos. O objetivo deste ajuste é ampliar a apresentação dos valores da conciliação.

A captura da área de trabalho oculta mostrou textos em branco de forma intermitente depois de redimensionar, embora os valores internos estivessem corretos e a captura maximizada mostrasse todos os valores. A conferência visual na área de trabalho normal foi solicitada ao usuário e ainda está pendente. A versão foi preparada para teste do usuário, sem declarar essa verificação visual concluída.

Durante a preparação houve tentativas de teste invalidadas por estado de conciliação previamente adiada, pressupostos incorretos sobre os pagamentos existentes, contagem de cabeçalhos de agrupamento e falhas transitórias no protocolo de arquivos da bancada. Essas tentativas não foram contadas como aprovações. Os casos corrigidos foram repetidos. O defeito de atualização visual observado no desenvolvimento levou à reaplicação do texto e à repetição da suíte completa.

Os testes não garantem compatibilidade com toda combinação de Windows, instalação antiga, base e antivírus. A análise anterior da Bitdefender citada no README diz respeito ao arquivo da versão 0.51.

## Pacote

`Instalar-Money-100-0.56.exe`

SHA-256 `c816d23b1e3f3b424414080e422a327da2d0cc8c7787849820b1f13810afe44f`
