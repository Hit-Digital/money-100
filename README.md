# Money 100

Extensão da Hit Digital para lançar débitos parcelados no Microsoft Money 99 em português, em contas correntes e cartões. O usuário informa o número de parcelas abaixo de **Montante** e confere o número, a data e o valor de cada lançamento antes de gravar.

## Versão 0.58 — candidata para avaliação interna

A 0.58 trata um problema reproduzido com o autocompletar de fornecedores: o Money pode copiar o Memo da última parcela, incluindo a identificação técnica do lote anterior. Ao confirmar uma **nova compra** sem lote pendente, a extensão preserva o texto do usuário e cria uma identificação nova. Transações existentes, marcadores inválidos ou ambíguos e lotes pendentes continuam protegidos.

Os avisos de recuperação agora mostram o fornecedor e a quantidade confirmada no controle, com os passos para cancelar apenas o rascunho atual, abrir **Novo** e preparar os campos vazios antes de usar **...**. Se o próprio Money preencher apenas o campo Número no novo débito, a extensão pede confirmação antes de limpar somente esse campo. Escolher Não preserva o rascunho; outros campos preenchidos ou uma transação existente continuam impedindo a preparação automática. Nenhum lote é apagado, nenhuma parcela é presumida como ausente e nenhuma recuperação é automática.

As duas mensagens relatadas em 22/12 foram reproduzidas nas versões 0.55 e 0.57 com um lote interrompido e um rascunho preenchido. Isso confirma o funcionamento dessas proteções, mas **não identifica a causa da interrupção original no cliente**. O defeito do autocompletar foi reproduzido separadamente. Os ajustes de ordenação e da barra lateral da conciliação da 0.57 foram preservados.

Consulte [diagnóstico, testes e limites da 0.58](VALIDACAO-0.58.md). Esta candidata não foi enviada ao cliente.

### Diagnóstico de lote somente para suporte

`diagnosticar-lotes.ps1` lê os diários da extensão e produz um resumo JSON com fase, versão, quantidades e hash. Não abre nem altera a base, não modifica diários e não mostra fornecedor, conta, Memo, valores ou datas de parcelas. Esse resumo **não comprova quais parcelas existem na movimentação**. Não apague diários ou refaça uma compra inteira para contornar um lote pendente.

## Versão 0.57

A versão 0.57 amplia a barra lateral da conciliação para manter os rótulos e os valores na mesma linha, alinhados em duas colunas. A largura considera a fonte dos campos monetários e reserva espaço para valores elevados e negativos.

As posições verticais das linhas, instruções e botões do Money são preservadas. A grade de transações é deslocada para a direita e mantém sua rolagem horizontal em janelas menores. Ao sair da conciliação, a disposição nativa é restaurada.

A versão 0.56 colocava os valores abaixo dos rótulos. Embora eles ficassem legíveis, esse deslocamento vertical prejudicava o alinhamento de algumas divisórias e instruções. A 0.57 substitui essa apresentação por uma barra mais larga.

## Alterações da versão 0.56

A versão 0.56 acrescenta os dois ajustes aprovados para as contas e a conciliação bancária.

- Ao abrir uma conta, a movimentação fica em ordem crescente de data, com a primeira linha selecionada e visível. O filtro da conta é preservado. A extensão não volta ao início enquanto o usuário percorre a lista ou preenche um lançamento.
- A apresentação dos valores da conciliação foi ampliada para evitar `#####`. A 0.57 mantém essa melhoria usando a barra lateral mais larga, sem acrescentar linhas. Os valores, a moeda e os cálculos continuam sendo os do Money. O limite nativo de entrada permanece em 14 dígitos no total, incluindo os centavos.

As melhorias usam funções nativas da versão verificada do Money 99. O adaptador da tela de contas verifica também o SHA-256 de `mpacct.dll` antes de instalar a alteração em memória. Os arquivos originais do Money não são modificados no disco.

O [relatório da versão 0.56](VALIDACAO-0.56.md) preserva o histórico dos testes anteriores. O [relatório da versão 0.57](VALIDACAO-0.57.md) registra as verificações de alinhamento, valores, redimensionamento e restauração da grade, além dos limites dos ensaios locais.

### Correções anteriores

A versão 0.55 corrige a abertura de instalações que guardam as DLLs do Money 99 somente na subpasta System. Após validar os arquivos, o lançador usa a pasta dos componentes como diretório inicial e a inclui no PATH somente do processo do Money. O PATH permanente do Windows e os arquivos da instalação original não são alterados.

O teste da versão 0.54 tinha componentes também na pasta principal e não cobriu a abertura com DLLs exclusivamente em System. Na 0.55, esse cenário foi reproduzido com o executável e as quatro DLLs recebidos do cliente e uma cópia de uma base de testes local. Foram gravadas três parcelas no cartão e três na conta corrente. A base foi fechada e reaberta para conferir os seis lançamentos. A abertura com componentes somente na raiz também foi verificada.

A versão 0.54 corrige a identificação da base aberta quando o Restart Manager do Windows falha dentro do processo do Money. A extensão consulta os arquivos abertos no próprio processo e compara a identidade do arquivo financeiro. Em sistemas sem essa consulta, mantém a verificação anterior. Uma base diferente ou aberta apenas por outro processo continua sendo recusada.

Também trata a retirada do zero inicial em datas usadas no campo Número. Por exemplo, se o Money armazenar 8/12/2026, a listagem exibe 08/12/2026 1/3. A comparação só aceita datas equivalentes ou referências exatamente iguais. O preenchimento dos controles nativos agora obtém o editor de texto depois de dar foco ao campo.

O teste no Money real usou o executável e as quatro DLLs recebidos do cliente e uma cópia de uma base de testes local. Foram gravados R$ 100,00 em três parcelas no cartão, com vencimentos mensais, e R$ 100,00 em três parcelas na conta corrente, com intervalo de 30 dias. A base foi fechada e reaberta para conferir os seis lançamentos. Os arquivos originais foram preservados e as configurações locais foram restauradas.

A versão 0.53 acrescenta suporte a uma terceira cópia verificada do `MSMONEY.EXE` do Money 99 em português (7.00.0723), recebida de uma instalação de cliente. Os cabeçalhos e todas as seções fora dos recursos são idênticos à referência da mídia. A diferença está restrita a um recurso de 149 bytes. As quatro DLLs também são idênticas às referências.

O suporte às duas cópias anteriores foi mantido. O lançador verifica a identificação SHA-256 do executável inteiro e dos quatro componentes exigidos. Os componentes podem estar ao lado do executável ou na subpasta `System`. Se houver cópias nos dois locais, todas precisam corresponder às referências. Outras cópias do executável continuam sujeitas à validação.

Para atualizar, feche o Money, execute o novo instalador e abra o atalho **Money 100**. Quando solicitado, selecione o `MSMONEY.EXE` da sua instalação habitual. Se a cópia do executável for desconhecida, o aviso mostrará o SHA-256 que pode ser enviado ao suporte. A verificação acontece antes de abrir a base financeira.

O pacote de cada versão contém o manifesto `SHA256SUMS.txt`. Para conferir o instalador recebido, abra o PowerShell na pasta do download e execute `Get-FileHash .\Instalar-Money-100-0.57.exe -Algorithm SHA256`, comparando o resultado com o manifesto entregue junto do arquivo.

A análise da Bitdefender descrita abaixo se refere ao lançador da versão 0.51. O instalador 0.57 não tem assinatura digital.

## Alerta de antivírus na versão 0.51

Em 2 de dezembro de 2026, a Bitdefender analisou o `Money 100.exe`, confirmou que o arquivo estava limpo e informou que removeria a detecção nas atualizações seguintes. O alerta da Bitdefender para esse arquivo foi um **falso positivo**, conforme o chamado `01208571`.

Uma possível explicação para o alerta é a forma como a extensão funciona. Para exibir o campo **Parcelas** logo abaixo de **Montante**, o Money 100 altera a tela do Microsoft Money 99 enquanto ele está aberto, sem modificar o executável original no disco. Antivírus podem sinalizar esse tipo de interação entre dois programas por precaução. A Bitdefender não informou o motivo exato da detecção.

### Histórico da distribuição

A distribuição para clientes foi suspensa após o alerta. Na análise apresentada em 2 de dezembro de 2026, nove de 67 mecanismos do VirusTotal sinalizaram o ZIP. A tabela identifica o pacote e o instalador daquela análise.

| Arquivo analisado | SHA-256 verificado localmente |
| --- | --- |
| `Instalar-Money-100.zip` | `ab93c086c9284e12eb621055978a808f076c8ece365c620fabb486353bb1149e` |
| `Instalar-Money-100.exe` dentro do ZIP | `1a63efb86946cd3b735217528f6fa8f5317635b780e3323d5297dfebb3ed758d` |

## Compilação

Os scripts utilizam o Visual Studio 2022 Community no caminho padrão do Windows, com a carga de trabalho de C++ para desktop, compilador x86 e Windows SDK. Execute o comando abaixo em PowerShell na raiz do repositório.

```powershell
.\build_client.cmd
```

A compilação gera a extensão `MoneyParcelas.dll`, o lançador `Money 100.exe` e o instalador `Instalar-Money-100.exe`.

## Testes

Execute `.\build.cmd` para compilar e testar o cálculo, as datas, a conferência, a exibição, a recuperação de lotes, o lançador e a instalação em uma pasta temporária. O teste de integração usa uma janela simulada em uma área de trabalho isolada. Os testes criam seus próprios dados.

Para testar a compatibilidade com as três referências locais, defina `MONEY99_TEST_EXE` com o caminho completo de `MSMONEY.EXE` da instalação de teste, `MONEY99_TEST_EXE_MEDIA` com o caminho do executável da mídia extraída e `MONEY99_TEST_EXE_CLIENT` com o caminho da terceira cópia verificada. Cada referência deve estar acompanhada das quatro DLLs. Execute `.\build.cmd`. Os testes usam cópias temporárias para verificar arquivos alterados, ausentes e divergentes nas duas pastas. Os executáveis e DLLs do Money 99 são fornecidos localmente e não fazem parte deste repositório.

A suíte também verifica a identificação direta de um arquivo aberto pelo processo, a rejeição de um arquivo aberto apenas por outro processo e a exclusão do identificador temporário usado para consultar os metadados. Os testes de exibição cobrem datas com zero inicial, anos bissextos e referências que não são datas.

Os testes do lançador também conferem a seleção da pasta de componentes, o diretório inicial do processo filho, a busca das DLLs, os caminhos com acentos e a preservação do PATH do processo pai.

Os testes da tela de contas verificam a seleção e a rolagem na abertura, a preservação do filtro, a navegação sem saltos, a proteção de rascunhos e a recriação da janela. Os testes da conciliação verificam o espaço dos valores, a estabilidade do layout e a passagem integral dos valores e parâmetros ao formatador nativo.
