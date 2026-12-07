# Money 100

Extensão da Hit Digital para lançar débitos parcelados no Microsoft Money 99 em português, em contas correntes e cartões. O usuário informa o número de parcelas abaixo de **Montante** e confere o número, a data e o valor de cada lançamento antes de gravar.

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

Para incluir a verificação de compatibilidade com uma instalação local do Money 99 em português, defina `MONEY99_TEST_EXE` com o caminho completo de `MSMONEY.EXE` antes de executar `.\build.cmd`.
